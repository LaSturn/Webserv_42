#ifndef CGIPROCESS_HPP
#define CGIPROCESS_HPP

#include <iostream>
#include <string>
#include <vector>
#include <cctype>
#include <ctime>
#include <sys/types.h>
#include <cstddef>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <cstring>
#include <sstream>
#include <errno.h>
#include <signal.h>
#include "CgiExecutionResult.hpp"
#include "CgiProcess.hpp"
#include "RouteResult.hpp"
#include "Request.hpp"

class Request;
class RouteResult;

// Objet représentant un CGI vivant.
// ce CGI précis, lancé pour cette requête, avec ses fd, son pid, son output, son état courant”

class CgiProcess
{
public:
	CgiProcess();
	~CgiProcess();

	// Démarre le CGI: crée les pipes, prépare argv/envp, fait fork(), dup2() et execve() dans l’enfant.
		// Côté parent: garde les fds nécessaires (stdin du CGI en écriture, stdout du CGI en lecture) en non-bloquant.
	bool executeCgi(const Request& request, const RouteResult& route, const ServerConfig& Config);
	CgiExecutionResult buildResult() const;  // quand le CGI est terminé, on transforme proprement l’état vivant en résultat final (objet final). -> evite d exposer l'état interne du processus au rest du serveur!

	
	bool wantsRead() const; // surveiller _stdoutReadFd en lecture ?”
	bool wantsWrite() const;// surveiller _stdinWriteFd en écriture ?”

	void handleWrite(); // Body (Resquest) epoll dit “tu peux écrire” sur stdin du CGI. Écrit une partie de _inputBuffer à partir de _inputOffset, puis met à jour _inputOffset.
	void handleRead(); // Response: epoll dit “tu peux lire” sur stdout du CGI. Lit et append dans _outputBuffer. 

	static const int CGI_TIMEOUT_SECONDS = 30; // Timeout CGI en secondes
	void updateProcessState(); //gére waitpid
	bool cgiIsComplete(); // indique si CGI est terminé
	bool hasTimedOut(time_t now) const; 
	void markStdinAsClosed(); // invalide le fd stdin après fermeture manuelle
	void forceStdoutEof();

	// forcer la fermeture
	void terminate(); // stop cgi et ferme fds
	void terminate(CgiResultType reason); // force a final result type (e.g. CGI_TIMEOUT)

	// éviter double free
	bool isCleanedUp() const;	// vérifier si déja nettoyé
	void markCleanedUp();		// marquer commme "deja supp"
	
	// Getters
	pid_t getPid() const;
	int getStdoutFd() const;
	int getStdinFd() const;
	int getClientFd() const;
	const std::string& getOutput() const;
	int getExitStatus() const; // Code de sortie du process 

	// Setters
	void setClientFd(int fd);

private:

	CgiProcess(const CgiProcess&); // interdit la copie d’un CgiProcess 
	CgiProcess& operator=(const CgiProcess&); // interdit l’affectation/copier-coller 

	pid_t _pid;             // PID du Cgi (dans le parent)
	int _stdinWriteFd;      // Extrémité écriture du pipe vers stdin du CGI (côté parent). Request (body) : Serv -> CGI
	int _stdoutReadFd;      // Extrémité lecture du pipe depuis stdout du CGI (côté parent). Response : GCI -> Serv
	int    _clientFd;       // le Fd du client

	std::string _inputBuffer;	// Ce qui doit être envoyer au CGI sur stdin (body de la requête).
	size_t      _inputOffset; 	// Offset de _inputBuffer (pour écrire en plusieurs fois sans bloquer).
	std::string _outputBuffer; 	// Tout ce que le CGI a écrit sur stdout (Response: headers CGI + body).


	time_t _startTime;	
	int _exitStatus;		// code sortie stocké après waitpid

	bool _stdinClosed;		// flag: plus rien a recevoir dans stdin
	bool _stdoutEof;		// flag: vrai si EOF reçu (plus rien a lire)
	bool _exitStatusCollected;	// flag: true lorsque waitpid() a confirmé la terminaison du processus et que son statut de sortie a été récolté (plus de zombie)
	bool _cleanedUp;		// flag: déja nettoyé?
	bool _hasForcedResult;	// flag: marquer forcer à s arreter avant de terminer normalement (kill ou timeout)	
		
	CgiResultType _forcedResultType;	// stocker cause de la mort forcé du Cgi 
	

	std::vector<std::string> _envStorage;   // Stocke les strings "KEY=VALUE" pour qu’elles restent en mémoire.
	std::vector<char*> _envp;               // Tableau de char* (pointeurs vers c_str() de _envStorage) à passer à execve.
	std::vector<std::string> _argvStorage;  // Stocke les arguments (ex: chemin script, options).
	std::vector<char*> _argv;               // Tableau char* à passer à execve.

	bool buildEnv(const Request& request, const RouteResult& route, const ServerConfig& config); //Construit les variables d’environnement CGI (REQUEST_METHOD, QUERY_STRING, CONTENT_LENGTH, etc.).
	bool buildArgv(const RouteResult& route);   // Construit les arguments du process (interpréteur + script + éventuellement path_info).
	void cleanupFds();  						// Ferme proprement les fds du parent (et remet à -1)
	static int mapCgiResultTypeToHttpStatus(CgiResultType type); // maping type avec code
	
};

#endif
