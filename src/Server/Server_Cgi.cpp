#include "Server.hpp"

// créer et enregistrer un CGI pour un client donnée
bool Server::setupCgiForClient(int clientFd, Client& client, RouteResult& result, ServerConfig& cfg)
{
    CgiProcess* cgi = new CgiProcess();
    CgiHandler handler;

    if (!handler.launch(*cgi, client.request, result, cfg))
    {
        delete cgi;
        client.response = Response::buildError(500, cfg);
        client.hasResponse = true;
        client.closeAfterResponse = true;
        return false; // Échec : le CGI n'a pas pu démarrer
    }

    // Le CGI a démarré avec succès
    _activeCgis.insert(cgi);
    cgi->setClientFd(clientFd);
    client.cgiInProgress = true;

    int serverReadFromCgiFd = cgi->getStdoutFd();
    int serverWriteToCgiFd  = cgi->getStdinFd();

    // Surveiller la sortie du CGI : le serveur lit depuis ce fd.
    struct epoll_event evRead;
    evRead.events  = EPOLLIN | EPOLLRDHUP | EPOLLERR;
    evRead.data.fd = serverReadFromCgiFd;
    epoll_ctl(_epollfd, EPOLL_CTL_ADD, serverReadFromCgiFd, &evRead);
    _cgiFdMap[serverReadFromCgiFd] = cgi;

    /// Surveiller l'entrée du CGI : le serveur écrit le body vers ce fd.
    if (serverWriteToCgiFd != -1)
    {
        struct epoll_event evWrite;
        evWrite.events  = EPOLLOUT | EPOLLRDHUP | EPOLLERR;
        evWrite.data.fd = serverWriteToCgiFd;
        epoll_ctl(_epollfd, EPOLL_CTL_ADD, serverWriteToCgiFd, &evWrite);
        _cgiFdMap[serverWriteToCgiFd] = cgi;
    }

    return true; // Succès : epoll va maintenant surveiller les pipes du CGI
}

// but: écriture vers (stdin) du CGI (exemple body)
// Écrit en non-bloquant et ferme stdin une fois terminé.
void Server::cgiHandleWriteToCgi(int pipeFd)
{
	// Retrouver le CGI associé à ce pipe.
	std::map<int, CgiProcess*>::iterator it =_cgiFdMap.find(pipeFd);

	if (it == _cgiFdMap.end())
		return;

	CgiProcess* cgi = it->second; // accès au processus CGI

	cgi->handleWrite();


	// si plus besoin d ecrire - retirer EPOLLOUT
	if (!cgi->wantsWrite()) // est ce qu il reste des données a envoyer au CGI?
	{
		epoll_ctl(_epollfd, EPOLL_CTL_DEL, pipeFd, NULL);
		close(pipeFd);
		cgi->markStdinAsClosed();  // invalider dans l'objet
		_cgiFdMap.erase(pipeFd);
	}
}

// but: lire stdou du CGI puis produire la réponse client
    // appelé en boucle en EPOLLIN
void Server::cgiHandleReadToSever(int pipeFd)
{
    
    std::map<int, CgiProcess*>::iterator it = _cgiFdMap.find(pipeFd);
    if (it == _cgiFdMap.end())
    {
        return;
    }
    
    //CgiProcess* &cgi = it->second;
    CgiProcess* cgi = it->second;
    
    cgi->handleRead();
    cgi->updateProcessState();

	// 3 tant que le CGI n est pas fini ->  return (attendre plus de EPOLLIN)
	if (!cgi->cgiIsComplete())
		return;

	// 4 CGI terminé -> construire la réponse
	CgiExecutionResult result = cgi->buildResult();
	
	// retrouver client associé
	int clientFd = cgi->getClientFd(); // a ajouter encore

	// 5 vérifier que le client existe encore 
	std::map<int, Client>::iterator itClient = _clients.find(clientFd);
	if (itClient == _clients.end())
    {
        cleanupCgi(cgi); 
        return;          
    }
	
	// client stocké dans la map
	Client &client = itClient->second;

// 6 transformer sortie CGI -> HTTP Response

	// CGI en erreur
	if (result.resultType != CGI_OK) // le script CGI a foiré!
	{
		// "500 Internal Server Error"
		client.response = Response::buildError(500, _configs[client.serverIndex]);
		client.closeAfterResponse = true;
	}

	// CGI OK (Status: 200 OK)
	else
	{
		// parse CGI output HTTP -> Response propre
		CgiResponseParser parser;
		client.response = parser.parseCgiToResponse(result.rawOutput);
	}

	// injection dans client
	client.response.build(); // reconnecter CGI dns pipline HTTP normal
	client.hasResponse = true;

	// 7 nettoyage complet du CGI 
	cleanupCgi(cgi);

	// 8 bascule vers EPOLLOUT (retour logique HTTP classique)
	struct epoll_event ev;
	ev.events = EPOLLOUT | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
	ev.data.fd = clientFd;

	epoll_ctl(_epollfd, EPOLL_CTL_MOD, clientFd, &ev);
}


// but détecter les CGI bloqués (timeOut), les tuer et rép 504
void Server::checkCgiTimeouts()
{
    time_t now = time(NULL);
    
    // Copie du set des _activeCgis
    std::vector<CgiProcess*> snapshot(_activeCgis.begin(), _activeCgis.end());

    // parcouir tout les cgi
    for (size_t i = 0; i < snapshot.size(); ++i)
    {
        CgiProcess* cgi = snapshot[i]; // réc. ptr vers cgiProcess existant
        
        // Vérifier que ce CGI est toujours actif
        if (_activeCgis.find(cgi) == _activeCgis.end())
            continue; // déjà nettoyé entre-temps, ingnore
            
        if (!cgi->hasTimedOut(now))
            continue; // pas time out on ignore
        
        // a timeout nettoyage
        int clientFd = cgi->getClientFd();
        cgi->terminate(CGI_TIMEOUT); // tuer cgi

        // const. rép 504
        std::map<int, Client>::iterator itClient = _clients.find(clientFd);
        if (itClient != _clients.end())
        {
            Client &client = itClient->second;
            client.response = Response::buildError(504, _configs[client.serverIndex]);
            client.hasResponse = true;
            client.closeAfterResponse = true;

            epoll_event ev;
            ev.events  = EPOLLOUT | EPOLLRDHUP | EPOLLHUP | EPOLLERR;
            ev.data.fd = clientFd;
            epoll_ctl(_epollfd, EPOLL_CTL_MOD, clientFd, &ev);
        }

        cleanupCgi(cgi);
    }
}

// but: supprimer completment un CGI du serveur
void Server::cleanupCgi(CgiProcess* cgi)
{
    if (!cgi || cgi->isCleanedUp())
        return;

    std::vector<int> fdsToRemove;
    for (std::map<int, CgiProcess*>::iterator it = _cgiFdMap.begin();
         it != _cgiFdMap.end(); ++it)
    {
        if (it->second == cgi)
            fdsToRemove.push_back(it->first); // stocke les deux pipes
    }

    for (size_t i = 0; i < fdsToRemove.size(); ++i)
    {
        epoll_ctl(_epollfd, EPOLL_CTL_DEL, fdsToRemove[i], NULL);
        _cgiFdMap.erase(fdsToRemove[i]);
    }

    // Le destructeur ferme les fds encore ouverts
    cgi->markCleanedUp();
    _activeCgis.erase(cgi);
    delete cgi;
}

// But: fermer complètement une connection client et supprimer tous les Cgi qui lui appartiennent
void Server::closeClient(int clientFd)
{
    
    // suppression du client ds epoll
    epoll_ctl(_epollfd, EPOLL_CTL_DEL, clientFd, NULL);
    close(clientFd);
    _clients.erase(clientFd);

    std::vector<CgiProcess*> cgisToKill;
    for (std::set<CgiProcess*>::iterator it = _activeCgis.begin(); it != _activeCgis.end(); ++it)
    {
        // chercher pour les cgi du client
        CgiProcess* cgi = *it;
        if (cgi->getClientFd() == clientFd)
            cgisToKill.push_back(cgi);
    }

    // nettoyer tout les cgi de ce client
    for (size_t i = 0; i < cgisToKill.size(); ++i)
        cleanupCgi(cgisToKill[i]);
}
