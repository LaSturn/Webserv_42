
#include "../../include/CgiProcess.hpp"

/* --- Constructeur & Destructeur ---*/

// initialisation tous les membre à un état neutre et cohérent
CgiProcess::CgiProcess()
{	
		_pid = -1; 					// PID du processus enfant CGI
		_stdinWriteFd = -1;  		// Pipe pour écrire dans le CGI (stdin)
		_stdoutReadFd = -1;			// Pipe pour lire la réponse du CGI (stdout)
		_clientFd = -1;				// FD du client associé à ce CGI
		_inputBuffer = "";			// Body HTTP à envoyer au CGI
		_inputOffset = 0;			// Position dans _inputBuffer (écriture partielle)
		_outputBuffer = ""; 		// Réponse du CGI accumulée
		_startTime = 0;				// Moment du lancement (pour timeout)
		_stdinClosed = false; 		// Pipe stdin fermé ? false (ouvert), true (fermé)
		_stdoutEof = false;			// Fin de la réponse lue ? false (pas fini), true (EOF)
		_exitStatusCollected = false;	// Processus CGI terminé et nettoyé ? false (en vie), true (mort)
		_exitStatus = 0;			// Code de sortie du CGI: 0 (succès), 127 (execve raté), 139 (segfault)
		_hasForcedResult = false;	// Termination forcée ?  false (normal), true (timeout/kill)
		_forcedResultType = CGI_OK; // Raison de la force enum:  CGI_TIMEOUT, CGI_KILLED
		_cleanedUp = false;
}

// Destructeur: nettoyage final du processus enfant si encore vivant
CgiProcess::~CgiProcess() 
{
	
	if (_pid > 0 && !_exitStatusCollected) 
	{
		terminate(CGI_KILLED);
	}

	if (_stdinWriteFd != -1)
	{
		close(_stdinWriteFd);
		_stdinWriteFd = -1;
	}

	if (_stdoutReadFd != -1)
	{
		close(_stdoutReadFd);
		_stdoutReadFd = -1;
	}
}

/* ---  Lancement CGI  ---*/

bool CgiProcess::executeCgi(const Request& request, const RouteResult& route, const ServerConfig& config)
{
	// 1 préparer build argv/envp
	if (!buildArgv(route))
		return false;
	if (!buildEnv(request, route, config))
		return false;

	// 2 préparer buffer (body à envoyer de Request)
	_inputBuffer = request.getBody();  
	_inputOffset = 0;
	_stdinClosed = false;

	// 3 créer les 2 pipes
		// 	pipefd[0] = read end = lecture
		//	pipefd[1] = write end = écriture
	int stdinPipe[2];
	int stdoutPipe[2];

	if (pipe(stdinPipe) == -1)
		return false;

	if (pipe(stdoutPipe) == -1)
	{
		close(stdinPipe[0]);
		close(stdinPipe[1]);
		return false;
	}

	// 5 fork  (copie du processus)
	pid_t pid = fork();

	if (pid < 0) // Error
	{
		close(stdinPipe[0]);
		close(stdinPipe[1]);
		close(stdoutPipe[0]);
		close(stdoutPipe[1]);
		return false;
	}


	// Dans enfant (SCRIPT)
	else if (pid == 0)
	{
		// 1 extrémité inutiles
		close(stdinPipe[1]);
		close(stdoutPipe[0]);

		// 2 rediriger les pipes vers stdin/stdout
		dup2(stdinPipe[0], STDIN_FILENO);
		dup2(stdoutPipe[1], STDOUT_FILENO);

		// 3 fermer les anciens fd après dup2
		close(stdinPipe[0]);
		close(stdoutPipe[1]);

		// 4 Se placer dans le répertoire du script
		std::string fullScriptPath = route.cgi_script_path; // "/tmp/www/cgi-bin/test.py";
		std::string scriptDirectory;

		// Chercher le dernier '/' pour extraire le dossier
		size_t lastSlashPos = fullScriptPath.find_last_of('/');
		// CAS 1 : "/tmp/www/cgi-bin/script.py") → Extraire le dossier parent
		if (lastSlashPos != std::string::npos)
		{
			scriptDirectory = fullScriptPath.substr(0, lastSlashPos);
		}
		// CAS 2 : "script.py" → Le script dans répertoire courant,
		else
		{
			scriptDirectory = ".";
		}
		// Changer de répertoire
		if (chdir(scriptDirectory.c_str()) != 0)
		{
			_exit(127);
		}

		// 5 exécuter le script 
		execve(_argv[0], &_argv[0], &_envp[0]);
			//_argv[0]: chemin interpérteur
			// &_argv[0]: adr 1er el. du tableau argv
			// &_envp[0]: idem

		// 6 si exceve échoue -> quitter 127 = executable n a pas pu être lancé
			// rem: script si lancé termine tout seul
		_exit(127); 
	}

	// Dans le parent (WEBSERV) pid > 0 pid 
	else
	{
		_pid = pid; // stocker le pid du child

		// fermer extrémité inutiles
		close(stdinPipe[0]);
		close(stdoutPipe[1]);

		// Sauvegarde les 2 Fd pour l'I/O
		// Pipe 1 (Corps HTTP envoyé vers CGI) : utilisé ds handleWrite pour injecter le body
		_stdinWriteFd = stdinPipe[1];
		//Pipe 2 (Réponse CGI envoyée au serveur) : utilisé dans epoll pour lirer la réponse
		_stdoutReadFd = stdoutPipe[0];

		// initialiser les flags
		_startTime = time(NULL);
		_stdoutEof = false;
		_exitStatusCollected = false;

		// Gérer le cas GET (sans body) 
		bool hasBody = !_inputBuffer.empty();
		_stdinClosed = !hasBody;
		
		if (hasBody) // Cas POST (hasBody = true) 
		{
			fcntl(_stdinWriteFd, F_SETFL, O_NONBLOCK); // garder le pipe ouvert pour écrire le body
		}
		else // GET : pas de body à envoyer
		{
			close(_stdinWriteFd); // Ferme le pipe d'écriture directement
			_stdinWriteFd = -1; // Invalide le fd
		}

		// Pour lire la réponse du CGI
		fcntl(_stdoutReadFd, F_SETFL, O_NONBLOCK); // Toujours non-bloquant
	}

	return true;

}

/* ---  I/O non-bloquant ---*/

// Est-ce que le serveur doit encore écrire dans le stdin du CGI ?
	//surveille EPOLLOUT : Serv -> CGI -> body de la requête
bool	CgiProcess::wantsWrite()	const 
{
	if (_stdinClosed)
		return false;
	// si il reste des données à écire
	return true;
}

//Est-ce que le serveur doit encore lire la sortie du CGI ? (réponse du script : EOF)
	// EPOLLIN : Cgi -> Serv
bool	CgiProcess::wantsRead() const 
{
	return (_stdoutEof == false);
}

// écriture partielle vers stdin du CGI (envoi prog. du body HTTP (POST))
void CgiProcess::handleWrite() 
{

	if (_stdinClosed)
		return;
	
	// gestion écriture partiel
	const char* remainingData = _inputBuffer.data() + _inputOffset;
	size_t remainingSize = _inputBuffer.size() - _inputOffset;
	ssize_t written = write(_stdinWriteFd, remainingData, remainingSize);

	// ok a écirt written bytes!
	if (written > 0)
	{
		_inputOffset += written;
		if (_inputOffset == _inputBuffer.size()) // fini
		{
			close(_stdinWriteFd);
			_stdinWriteFd = -1;
			_stdinClosed = true;
		}
	}

	else
	{
		return;
	}
}

// lecture prog de la sortie CGI vers serv (gère lecture partielle non bloquant)
void	CgiProcess::handleRead()
{
	
	if (_stdoutEof)
		return;

	char buf[4096];

	ssize_t bytesRead = read(_stdoutReadFd, buf, sizeof(buf));

	// lecture réussi
	if (bytesRead > 0)
	{
		_outputBuffer.append(buf, bytesRead);
	}

	// tout lut! EOF atteint!
	else if (bytesRead == 0)
	{
		_stdoutEof = true;
		close(_stdoutReadFd);
		_stdoutReadFd = -1;
	}
	else if (bytesRead == -1) // -1  
	{
		return; // sais pas si AEGAIN donc laisser tourner -> timeoute si erreur
	}
}

/* ---  Etat du process CGI ---*/

// récupérer état du processus enfant (waitpid)
void CgiProcess::updateProcessState() 
{
	// vérifier si déja terminé
	if (_exitStatusCollected || _pid <= 0)
		return;

	int status;
	pid_t	result = waitpid(_pid, &status, WNOHANG); // ! waitpid fait le nettoyage des process Zombie!!! (suppression de la table des processus)

	// cas 1: child vivant -> ne rien faire! on va revenir plus tard
	if (result == 0)
	{
		return;
	}

	// cas 2: result == _pid -> child est terminé (mort)
	else if (result == _pid)
	{
		// récupère le message
		if (WIFEXITED(status))
		{
			// terminé normalement
			_exitStatus = WEXITSTATUS(status); // récupère le code (0 = succès, 127 = execve raté)
		}
		
		else if (WIFSIGNALED(status)) //  script tué par un signal (SIGKILL, SIGSEGV...)
		{
			_exitStatus = 128 + WTERMSIG(status); //récupère le numéro du signal : SIGKILL (9) → 137 ou SIGSEGV (11) → 139
		}
		
		else
		{
			// cas rare
			_exitStatus = -1;
		}

		_exitStatusCollected = true;
	}

	// cas 3: result == -1 (erreur soit deja wiatpid ailleur soit bug) -> marqué comme terminé
	else 
	{
		// erreur waitpid
		_exitStatusCollected = true;
		_exitStatus = -1;
	}
}

// but: CGI complètement terminé?
	// 3 conditions
bool CgiProcess::cgiIsComplete()
{
	if (_pid <= 0)
		return true;
	if (!_stdinClosed || !_stdoutEof)
		return false;
	if (!_exitStatusCollected) // CGI est mort et récolté?
	{
		updateProcessState();
	
		if (!_exitStatusCollected) // forcer
		{
			_exitStatusCollected = true;
			_exitStatus = 0;
		}
	}
	return _exitStatusCollected;
}

// Détection du timeout CGI
bool CgiProcess::hasTimedOut(time_t now) const
{
	if (_exitStatusCollected)
		return false;

	time_t elapsedTime = now - _startTime;

	if (elapsedTime > CGI_TIMEOUT_SECONDS)
		return true;

	return false;
}


/* ---  Terminaison et nettoyage  ---*/

// mettre fin au CGI + nettoyer TOUT + laisser l’objet dans un état cohérent
void CgiProcess::terminate()
{
	terminate(CGI_KILLED);
}

// Termine + raison
void CgiProcess::terminate(CgiResultType what_CgiResultType)
{
	// Déjà propre
	if (_exitStatusCollected && _stdinWriteFd == -1 && _stdoutReadFd == -1)
		return;

	// 1. Tuer si vivant
	if (_pid > 0 && !_exitStatusCollected)
	{
		kill(_pid, SIGKILL); // kill -> process Zombie
		waitpid(_pid, NULL, 0); // nettoyage Zombie
	}

	 // 2. Fermer pipes
	if (_stdinWriteFd != -1)
	{
		close(_stdinWriteFd);
		_stdinWriteFd = -1;
	}

	if (_stdoutReadFd != -1)
	{
		close(_stdoutReadFd);
		_stdoutReadFd = -1;
	}

	// 3. Mémoriser la raison (pour buildResult)
	_hasForcedResult = true;
	_forcedResultType = what_CgiResultType;

	// 4. Marquer comme terminé 
	_stdinClosed = true;
	_stdoutEof = true;
	_exitStatusCollected = true;
	_pid = -1;
}

// but: forcer la fin de la lecture du CGI (simlue fin EOF) 
	// je décide j en ai plus besoin!
void CgiProcess::forceStdoutEof()
{
	if (_stdoutReadFd != -1)
	{
		close(_stdoutReadFd);
		_stdoutReadFd = -1;
	}
	_stdoutEof = true;
}

bool CgiProcess::isCleanedUp() const
{ 
	return _cleanedUp; 
}

void CgiProcess::markCleanedUp()
{
	_cleanedUp = true;
}

void CgiProcess::markStdinAsClosed()
{ 
	_stdinWriteFd = -1; 
	_stdinClosed = true;
}

/* ---  Résulat final CGI ---*/

// Analyse l etat du CGI et poduit un CgiExecutionResult avec trois infos : resultType, statusCode, rawOutput.
CgiExecutionResult CgiProcess::buildResult() const 
{
	CgiExecutionResult resultCgi;
	time_t now = time(NULL);

	// Priorité aux résultats forcés 
	if (_hasForcedResult)
	{
		resultCgi.resultType = _forcedResultType;
		resultCgi.rawOutput = "";
		resultCgi.statusCode = mapCgiResultTypeToHttpStatus(resultCgi.resultType);
		return resultCgi;
	}

// Détection de la cause réelle

	// timeOut a été déclanché
	if (hasTimedOut(now)) 
	{
		resultCgi.resultType = CGI_TIMEOUT;
		resultCgi.rawOutput = "";
	}

	// CGI pas encore mort (état anormal)
	else if (!_exitStatusCollected)
	{
		resultCgi.resultType = CGI_KILLED;
		resultCgi.rawOutput = "";
	}

	// execve() a échoué
	else if (_exitStatus == 127) 
	{
		resultCgi.resultType = CGI_EXEC_FAILED;
		resultCgi.rawOutput = "";
	}

	// le script a tourné mais a renvoyé une erreur!
	else if (_exitStatus != 0) 
	{
		resultCgi.resultType = CGI_BAD_OUTPUT;
		resultCgi.rawOutput = "";
	} 

// succès complet du CGI
	else // ici en ordre en transmet 200 et le output
	{
		// cas: valide mais pas de output!
		if (_outputBuffer.empty()) 
		{
			// script OK mais rien produit
			resultCgi.resultType = CGI_BAD_OUTPUT;
			resultCgi.rawOutput = "";
		}

		// cas : tout ok: j ai un output ( CGI_OK → 200 + rawOutput)
		else
		{
			resultCgi.resultType = CGI_OK;
			resultCgi.rawOutput = _outputBuffer; // sortie brute à parser
		}
		
	}

	resultCgi.statusCode = mapCgiResultTypeToHttpStatus(resultCgi.resultType);
	
	return resultCgi;
}

// but : trarduirer un valeur de l enum en code HTTP standard
int CgiProcess::mapCgiResultTypeToHttpStatus(CgiResultType type)
{
	switch (type) {
		case CGI_OK:           return 200;
		case CGI_FORK_FAILED:  return 500; // erreur interne serveur (fork raté)
		case CGI_EXEC_FAILED:  return 502; // mauvaise gateway (script introuvable)
		case CGI_TIMEOUT:      return 504;
		case CGI_KILLED:       return 500; // erreur interne (tué de force)
		case CGI_BAD_OUTPUT:   return 502; // mauvaise gateway (sortie invalide)
		default:               return 500;
	}
}
/* ---  Préparation execve ---*/

// but préparer les arguments pour excve()
/*
execve(
	"/usr/bin/python3",
	argv,
	envp
);

où

argv[0] = "/usr/bin/python3";
argv[1] = "/var/www/cgi-bin/test.py";
argv[2] = NULL;
*/
bool CgiProcess::buildArgv(const RouteResult& route)
{
	_argvStorage.clear();
	_argv.clear();

	// un executable doit toujours etre défini
	if (route.cgi_interpreter_path.empty())
		return false;

	// argv[0] : programme exécuté par execve().
    // Peut être un interpréteur (python3, php-cgi)
    // ou directement un exécutable CGI autonome.
	_argvStorage.push_back(route.cgi_interpreter_path);

	// argv[1] : ressource CGI demandée.
    // Obligatoire pour les interpréteurs (python3 script.py).
    // Pour un exécutable CGI autonome (ex: cgi_test du tester),
    // cet argument est généralement ignoré, il est donc ajouté
    // uniquement lorsqu'il est disponible.
    if (!route.cgi_script_path.empty())
		_argvStorage.push_back(route.cgi_script_path);

	// Conversion std::string -> char*[] attendu par execve().
	for (size_t i = 0; i < _argvStorage.size(); ++i)
		_argv.push_back(const_cast<char*>(_argvStorage[i].c_str()));
	
	// execve() exige un tableau terminé par NULL.	
	_argv.push_back(NULL);

	return true;
}




/*
Prépare les variables d'environnement CGI standard que le script
pourra lire pour comprendre la requête HTTP.
	Convention importante : PATH_INFO, REQUEST_URI et SCRIPT_NAME contiennent le chemin HTTP de la requête (ex: /directory/youpi.bla),
	tandis que SCRIPT_FILENAME contient le chemin réel sur le disque. (adaptation pour tester!)
*/
bool CgiProcess::buildEnv(const Request& request, const RouteResult& route, const ServerConfig& config)
{
	_envStorage.clear();
	_envp.clear();

	std::string method = request.getMethod();
	if (method.empty())
		return false;
	_envStorage.push_back("REQUEST_METHOD=" + method);

	_envStorage.push_back("QUERY_STRING=" + request.getQuery());

	std::ostringstream ossLen;
	ossLen << request.getBody().size();
	_envStorage.push_back("CONTENT_LENGTH=" + ossLen.str());

	std::string contentType = request.getHeader("Content-Type");
	if (!contentType.empty())
		_envStorage.push_back("CONTENT_TYPE=" + contentType);

	_envStorage.push_back("SERVER_PROTOCOL=" + request.getVersion());

	_envStorage.push_back("GATEWAY_INTERFACE=CGI/1.1");

	// Chemins HTTP (vus par le client) — tous trois identiques ici
	std::string httpPath = request.getPath();
	_envStorage.push_back("SCRIPT_NAME=" + httpPath);
	_envStorage.push_back("PATH_INFO=" + httpPath);
	_envStorage.push_back("REQUEST_URI=" + httpPath);

	// SCRIPT_FILENAME : chemin réel du script sur le disque
	_envStorage.push_back("SCRIPT_FILENAME=" + route.cgi_script_path);

	_envStorage.push_back("SERVER_NAME=" + config.server_name);

	std::ostringstream ossPort;
	ossPort << config.port;
	_envStorage.push_back("SERVER_PORT=" + ossPort.str());

	// REDIRECT_STATUS : requis par PHP-CGI pour accepter d'exécuter
	_envStorage.push_back("REDIRECT_STATUS=200");

	// Transmettre TOUS les headers HTTP de la requête comme variables CGI
	// Format CGI : Header-Name → HTTP_HEADER_NAME (majuscules, tirets → underscores)
	const std::map<std::string, std::string>& headers = request.getHeaders();
	std::map<std::string, std::string>::const_iterator itHdr;
	for (itHdr = headers.begin(); itHdr != headers.end(); ++itHdr)
	{
		// Content-Type et Content-Length déjà gérés sans préfixe HTTP_
		if (itHdr->first == "content-type" || itHdr->first == "content-length")
			continue;

		std::string envName = "HTTP_";
		for (size_t i = 0; i < itHdr->first.size(); ++i)
		{
			char c = itHdr->first[i];
			if (c == '-')
				envName += '_';
			else
				envName += std::toupper(c);
		}
		_envStorage.push_back(envName + "=" + itHdr->second);
	}

	// Transformation en char* pour compatibilité execve
	// _envStorage possède les vraies chaînes, _envp pointe dessus
	for (size_t i = 0; i < _envStorage.size(); ++i)
		_envp.push_back(const_cast<char*>(_envStorage[i].c_str()));
	_envp.push_back(NULL);

	return true;
}

/* ---  Getters & Setters ---*/

void CgiProcess::setClientFd(int fd)
{
	_clientFd = fd;
}

int CgiProcess::getClientFd() const
{
	return _clientFd;
}

int	CgiProcess::getStdinFd() const
{
	return (_stdinWriteFd);
}

int	CgiProcess::getStdoutFd() const
{
	return (_stdoutReadFd);
}

int CgiProcess::getPid() const
{
	return _pid;
}



