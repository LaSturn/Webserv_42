#include "Server.hpp"

Server::Server(const std::vector<ServerConfig>& config) : _configs(config), _epollfd(-1) {}

// Destructeur ferme tout sans fuite ni fd zombie
Server::~Server()
{
	// Stop CGI en cours (!! sinon zombie + fd leaks)
	while (!_cgiFdMap.empty())
    {
        cleanupCgi(_cgiFdMap.begin()->second);
    }
	// fermeture des sockets clients
	for(std::map<int, Client>::iterator it = _clients.begin(); it != _clients.end(); it++)
	{
		epoll_ctl(_epollfd, EPOLL_CTL_DEL, it->first, NULL);
		close(it->first);// coupe toutes les connexions actives, kill tous les sockes TCP clients
	}
	_clients.clear();
		
	// fermer les socket d'écoute
	for(size_t i = 0; i < _listenSockets.size(); i++)
		close(_listenSockets[i]);
	_listenSockets.clear();
	
	// fermeture epoll
	if(_epollfd != -1)
	{
		close(_epollfd);
		_epollfd = -1;
	}	
}

// Initialise le serveur en créant tous les sockets d’écoute
// à partir des configurations (_configs).
void Server::init()
{
	for(size_t i = 0; i < _configs.size(); i++)
	{
		try
		{
			int newSocket = setupSocket(_configs[i]); //création du soket serveur
			_listenSockets.push_back(newSocket);
			_listenToConfig[newSocket] = i; // maping socket -> config (permet de savoir quel soket et lié a quel server)
			// DEBUG
			std::cout << "Server [" << _configs[i].server_name << " in listening on " << _configs[i].host << ":" << _configs[i].port << std::endl;
		}
		// si setupSocket échoue (port utilisé, bind impossible, permission refusé)
		catch (const std::exception &e)
		{
			std::cerr << "ERROR while initilising server " << _configs[i].port << " : " << e.what() << std::endl;
		}
	}
}

// Crée, et met en écoute un socket serveur (non-bloquant) 
int Server::setupSocket(const ServerConfig& config)
{
	struct addrinfo hints; // critères de recherche
	struct addrinfo *result; // liste des adresses possibles
	struct addrinfo *rp; // itérateur dans la liste
	int sockfd = -1;

	//caractere de recherche
	memset(&hints, 0, sizeof(addrinfo)); // nettoayage mémoire 
	hints.ai_family = AF_INET; // IPV4
	hints.ai_socktype = SOCK_STREAM; // TCP
	hints.ai_flags = AI_PASSIVE; // serveur passif, autorise bind(), indique "je veux écouter"
	
	// conversion port (int -> string)
	std::ostringstream oss;
	oss << config.port;
	std::string portStr = oss.str();

	// résolution IP/Port
	const char* hostNode = (config.host == "0.0.0.0"|| config.host.empty()) ? NULL : config.host.c_str();
	int status = getaddrinfo(hostNode, portStr.c_str(), &hints, &result);
	if(status != 0)
		throw std::runtime_error("getaddrinfo(): " + std::string(gai_strerror(status)));
	
	//getaddrinfo() renvoie une liste chainée de plusieur options
	//il faut creer un socket et bind sur chaqu une
	//jusqu a ce qu on tombe sur celle qui reussi

	// boucle de création soket
	for(rp = result; rp != NULL; rp = rp->ai_next)
	{
		//cération soket kernel (création du fd réseau dans le kernel)
		sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
		if(sockfd == -1)
			continue; // si erreur skip
		int opt = 1;

		// SO_REUSEADDR: permet de relancer serveurs sans "Adress already in use", évite blocage TIME_WAIT
		if(setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1)
		{
			close(sockfd);
			continue; //skip
		}
		// non bloquant (critique pour epoll)
		if (fcntl(sockfd, F_SETFL, O_NONBLOCK) == -1)
		{
			close(sockfd);
			continue; // skip
		}

		// FD_CLOEXEC: sécurité pour CGI
			// si je fait execve, le fd est fermé automatiquement -> évite fuite de fd vers process enfant!
		if (fcntl(sockfd, F_SETFD, FD_CLOEXEC) == -1)
		{
			close(sockfd);
			continue;
		}

		// bind: attache soket a IP et PORT -> "le serveur existe sur ce port"
		if(bind(sockfd, rp->ai_addr, rp->ai_addrlen) == 0)
			break; // succes !!! on arrète la boucle si succès!
		// cleanup échec: si bind échou on jette le socket et on tente la prochaine option
		close(sockfd); //next
	}

	freeaddrinfo(result); // libère la mémoire système

	// echec total
		// aucune config valide -> erreur critique
	if(rp == NULL)
		throw std::runtime_error("ERROR, port: " + portStr + " is impossible to bind");
	
	// transforme socket en serveur
		// accepte connexion entrantes
		// backlog = 128 clients en attente
	if(listen(sockfd,128) < 0)
	{
		close(sockfd);
		throw std::runtime_error("listen EEROR on port: " + portStr);
	}

	return(sockfd); // socket prêt pour epoll
}

// Lance la boucle principale du serveur.
// Initialise epoll, surveille les événements (connexions, lecture, écriture),
// et dispatch vers les handlers appropriés (client, CGI, etc.).
void Server::run()
{
    _epollfd = epoll_create(1);
    if(_epollfd == -1)
        throw std::runtime_error("epoll_create ERROR");

    fcntl(_epollfd, F_SETFD, FD_CLOEXEC);

    // Inscription des sockets d'écoute dans epoll
    for(size_t i = 0; i < _listenSockets.size(); i++)
    {
        struct epoll_event ev;
        ev.events = EPOLLIN;
        ev.data.fd = _listenSockets[i];
        if(epoll_ctl(_epollfd, EPOLL_CTL_ADD, _listenSockets[i], &ev) == -1)
            throw std::runtime_error("epoll_ctl listen socket ERROR");
    }

    std::cout << "Server online, waiting for connections..." << std::endl;

    struct epoll_event events[MAX_EVENTS];
    
    while(g_running)
    {
        int numEvent = epoll_wait(_epollfd, events, MAX_EVENTS, 1000);
        
        if(numEvent == -1)
        {
            if(errno == EINTR)
                continue;
            throw std::runtime_error("epoll_wait ERROR");
        }

        // Le traitement est délégué à une fonction dédiée
        for(int i = 0; i < numEvent; i++)
        {
            processEvent(events[i]);
        }

        // La vérification des timeouts
        checkCgiTimeouts();
    }
}

void Server::processEvent(struct epoll_event& event)
{
    int activefd = event.data.fd;
    uint32_t evFlags = event.events;


    // Fds CGI traités EN PREMIER : on lit/écrit les données AVANT
    // de traiter une éventuelle déconnexion (EPOLLHUP), sinon on
    // tronque la réponse du CGI quand il se termine vite.
    if (_cgiFdMap.find(activefd) != _cgiFdMap.end())
    {
        if (evFlags & EPOLLIN)
            cgiHandleReadToSever(activefd);
        else if (evFlags & EPOLLOUT)
            cgiHandleWriteToCgi(activefd);
        else if (evFlags & (EPOLLERR | EPOLLHUP | EPOLLRDHUP))
            handleEventError(activefd);
        return;
    }

    // 1. Priorité aux erreurs et déconnexions (pour les clients)
    if (evFlags & (EPOLLERR | EPOLLHUP | EPOLLRDHUP))
    {
        handleEventError(activefd);
        return;
    }

    // 2. Nouvelle connexion
    if (isListenSocket(activefd))
    {
        handleNewConnection(activefd);
        return;
    }

    // 3. Client normal HTTP
    if (evFlags & EPOLLIN)
        handleClientData(activefd);
    if (evFlags & EPOLLOUT)
        handleClientWrite(activefd);
}

void Server::handleEventError(int fd)
{

    if (_clients.find(fd) != _clients.end())
    {
        closeClient(fd);
        return;
    }
    
    if (_cgiFdMap.find(fd) != _cgiFdMap.end())
    {
        CgiProcess* cgi = _cgiFdMap[fd];
        
        // Forcer la fin du CGI avant de lire
        if (!cgi->cgiIsComplete())
        {
            cgi->forceStdoutEof();
            cgi->updateProcessState();
        }
        
        // Un seul appel à cgiHandleReadToSever — il fait tout le nettoyage
        cgiHandleReadToSever(fd);
        return;
    }
    
    epoll_ctl(_epollfd, EPOLL_CTL_DEL, fd, NULL);
}

bool Server::isListenSocket(int fd) const
{
    for(size_t j = 0; j < _listenSockets.size(); j++)
    {
        if(fd == _listenSockets[j])
            return true;
    }
    return false;
}

// Crée un objet Client pour chaque connexion et l’enregistre dans _clients.
void Server::handleNewConnection(int listenSocketFd)
{
	while (true)
	{
		// accepter la connexion
		struct sockaddr_in clientAddr;
		socklen_t clientAddrLen = sizeof(clientAddr);
		// créer un nouveau socket connecté: 1 client = 1 fd (lien direct server <-> client)
		int clientFd = accept(listenSocketFd, (struct sockaddr*)&clientAddr, &clientAddrLen);
		
		if (clientFd < 0) 
		{
			// Les autres erreurs sont rares mais pas graves
			if (errno != EAGAIN && errno != EWOULDBLOCK)
			{
				std::cerr << "accept() ERROR: " << strerror(errno) << std::endl;
			}
			return;
		}
		
		// configurer le socket client
		if (!configureClientSocket(clientFd))
            continue;

		// trouver la configurationn server associé
		size_t serverIndex = getServerIndex(listenSocketFd);
        if (serverIndex == (size_t)-1)
        {
            close(clientFd);
            continue;
        }

		// créer le client
		createAndRegisterClient(clientFd, serverIndex);

		// ajouter le client à epoll
		if (!addToEpoll(clientFd))
        {
            _clients.erase(clientFd);
            close(clientFd);
        }
	}
}

bool Server::configureClientSocket(int clientFd)
{

	// Rendre client non-bloquant
		if (fcntl(clientFd, F_SETFL, O_NONBLOCK) < 0)
		{
			std::cerr << "fcntl(F_SETFL) ERROR on client: " << clientFd << std::endl;
			close(clientFd);
			return false;
		}

		// eviter de "leaker" le fd dans un exec -> le fd se ferme automatiquement si on fait un execve()
		if (fcntl(clientFd, F_SETFD, FD_CLOEXEC) < 0)
		{
			std::cerr << "fcntl(F_SETFD) ERROR on client: " << clientFd << std::endl;
			close(clientFd);
			return false;
		}

		return true;
}

size_t Server::getServerIndex(int listenSocketFd)
{
	std::map<int, size_t>::iterator it = _listenToConfig.find(listenSocketFd);
	if (it == _listenToConfig.end())
	{
		std::cerr << "ERROR: listen socket not found in mapping\n";
		return (size_t)-1;
	}
	return it->second;
}

void Server::createAndRegisterClient(int clientFd, size_t serverIndex)
{
	Client newClient;
	newClient.fd = clientFd;
	newClient.serverIndex = serverIndex;
	newClient.hasResponse = false;
	newClient.closeAfterResponse = false;
    newClient.cgiInProgress = false;
	
	_clients[clientFd] = newClient;
	_clients[clientFd].request.setMaxBodySize(_configs[serverIndex].clientMaxBodySize);
}

bool Server::addToEpoll(int clientFd)
{
	struct epoll_event ev;
	ev.events = EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
	ev.data.fd = clientFd;
	
	if (epoll_ctl(_epollfd, EPOLL_CTL_ADD, clientFd, &ev) == -1)
	{
		std::cerr << "epoll_ctl() ERROR while adding client: " << clientFd << std::endl;
		return false;
	}
	return true;
}

void Server::handleClientData(int clientFd)
{
    std::map<int, Client>::iterator it = _clients.find(clientFd);
    if (it == _clients.end())
        return;
    
    Client &client = it->second;

    if (client.cgiInProgress)
        return ;

    ServerConfig &cfg = _configs[client.serverIndex];

    char buffer[CHUNK_SIZE];
    
    // Lecture d'un chunk
    ssize_t byteRead = recv(clientFd, buffer, sizeof(buffer), 0);
    
    if (byteRead > 0)
    {
        // On nourrit le parseur avec les nouvelles données
        bool requestComplete = client.request.feed(buffer, static_cast<size_t>(byteRead));
        
        // Si la requête n'est pas encore complète, on attend le prochain EPOLLIN
        if (!requestComplete)
            return; 

        // Requête complète ou erreur de parsing: on délègue le traitement
        processClientRequest(clientFd, client, cfg);
    }
    else if (byteRead == 0)
    {
        // Déconnexion propre du client
        std::cout << "client: " << clientFd << " clean exited" << std::endl;
        closeClient(clientFd);
    }
    else // byteRead < 0 (Erreur système)
    {
        closeClient(clientFd);
    }
}

// apres feed, si request tout complete
void Server::processClientRequest(int clientFd, Client& client, ServerConfig& cfg)
{
    // 1. Si le parsing a échoué (ex: 400 Bad Request, 413 Payload Too Large)
    if (client.request.hasError())
    {
        int errorCode = client.request.getErrorCode();
        client.response = Response::buildError(errorCode, cfg);
        client.hasResponse = true;  
        client.closeAfterResponse = true;
    }
    else
    {
        // 2. Le parsing est OK, on cherche la route
        RouteResult result = _router.resolve(client.request, cfg);
	
		if (result.location != NULL)
    	{
        	size_t limit = result.location->clientMaxBodySize;
        	if (limit == 0)
            		limit = cfg.clientMaxBodySize;

        	if (limit > 0 && client.request.getBody().size() > limit)
        	{
            		client.response = Response::buildError(413, cfg);
            		client.response.build();
            		client.hasResponse = true;
            		client.closeAfterResponse = true;

            		struct epoll_event ev;
            		ev.events  = EPOLLOUT | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
            		ev.data.fd = clientFd;
            		epoll_ctl(_epollfd, EPOLL_CTL_MOD, clientFd, &ev);
            		return;
        	}
    	}

        if (result.action == ROUTE_CGI)
        {
            // Si le CGI se lance correctement, on s'arrête là pour ce client.
            // Le client reste en EPOLLIN, epoll s'occupera du CGI en arrière-plan.
            if (setupCgiForClient(clientFd, client, result, cfg))
            {
                return; 
            }
            // Si false, l'erreur 500 est déjà préparée par setupCgiForClient, 
            // on continue pour basculer en EPOLLOUT.
        }
        else if (result.action == ROUTE_ERROR)
        {
            client.response = Response::buildError(result.status_code, cfg);
            client.response.build();
            client.hasResponse = true;
        }
        else // ROUTE_FILE, ROUTE_DIR, etc.
        {
            client.response = FileHandler::handle(client.request, result, cfg);
            client.response.build();
            client.hasResponse = true;
        }
    }

    // 3. Bascule le client en mode écriture pour envoyer la réponse préparée
    struct epoll_event ev;
    ev.events  = EPOLLOUT | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
    ev.data.fd = clientFd;
    epoll_ctl(_epollfd, EPOLL_CTL_MOD, clientFd, &ev);
}

// Gère l’envoi de la réponse HTTP au client (EPOLLOUT).
// Envoie la réponse en plusieurs chunks si nécessaire (send partiel),
void Server::handleClientWrite(int clientFd)
{
	std::map<int, Client>::iterator it = _clients.find(clientFd);
	if (it == _clients.end())
		return;
	

	Client &client = it->second;

	// protection
	if (!client.hasResponse)
		return; // signifie on s est réveillé en EPPOLOUT mais on n a rien a envoyer, on sort (incohérence)


	// on fait un seul envoi!!!
	std::string chunk = client.response.getNextChunk(CHUNK_SIZE); // récupère le NextChunk
    if (!chunk.empty())
	{
		// send: appel système réseau qui "pousse des octest vers la socket TCP" (ds le buffer d'envoi du kernel), en mode non-bloquant
		ssize_t sent = send(clientFd, chunk.data(), chunk.size(), MSG_NOSIGNAL);

		// Cas réussit (progression normale)
		if (sent > 0)
		{
			client.response.addBytesSent(static_cast<size_t>(sent)); // mets a jour le compteur 
		}

		else if (sent < 0)
		{
			// pas de vérification de errno ! on ferme directement car peut seulement etre une erreur!!!
			closeClient(clientFd);
			return; 
		}
	}


	// si réponse entièrement envoyée
	if (client.response.isFullySent())
	{

		// Réponse entièrement envoyée: décider keep-alive ou fermeture
		bool keepAlive = !client.closeAfterResponse && client.response.shouldKeepAlive(client.request);
	
		// si pas keepAlive -> on ferme
		if (!keepAlive)
		{
			closeClient(clientFd);
			return ;
		}
		
		// Reset pour keep-alive
				// pret pour parser une nouvelle requese (fin de la réponse en cours)
		client.request = Request();
		client.response = Response();
		client.hasResponse = false;
		client.closeAfterResponse = false;
        client.cgiInProgress = false;

		// Repasser en mode lecture
		// Bascule EPOLLOUT -> EPOLLIN
		struct epoll_event ev;
		ev.events = EPOLLIN | EPOLLRDHUP | EPOLLHUP | EPOLLERR; // EPOLLIN à suivre à la place de EPOLLOUT
		ev.data.fd = clientFd;
		epoll_ctl(_epollfd, EPOLL_CTL_MOD, clientFd, &ev);
	}
}
