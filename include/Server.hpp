#ifndef SERVER_HPP
#define SERVER_HPP

#include "Parsing.hpp"
#include "Request.hpp"
#include "Response.hpp"
#include "Router.hpp"
#include "CgiProcess.hpp" 
#include "CgiExecutionResult.hpp"  
#include "CgiHandler.hpp" 
#include "CgiResponseParser.hpp" 
#include "FileHandler.hpp"
#include "RouteResult.hpp"


#include <string>
#include <vector>
#include <map>
#include <set>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <netdb.h>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <asm-generic/socket.h>
#include <cerrno>
#include <cstddef>
#include <exception>
#include <iostream>
#include <ostream>
#include <sstream>
#include <sys/wait.h>
#include <csignal>


#define CHUNK_SIZE 4096 

extern volatile sig_atomic_t g_running;

// Représente un client connecté avec son état HTTP, sa réponse et son éventuel CGI.
struct Client
{
	// File descriptor du socket client utilisé pour toutes les opérations réseau.
	int fd;
	
	// Index du serveur configuré auquel ce client est rattaché.
	size_t			serverIndex; //pour le mapping server

	// Objet de parsing HTTP persistant pour reconstruire la requête.
	Request 		request;
	
	// Réponse HTTP en cours d’envoi (gère aussi l’envoi partiel).
	Response 		response;
	
	// Indique si une réponse est prête ou en cours d’envoi.
	bool 			hasResponse;

	// Indique si la connexion doit être fermée après la réponse.
	bool 			closeAfterResponse;

	// Flag pour marquer qu'un cgi est en cours
	bool			cgiInProgress;
};


#define MAX_EVENTS 64 // nb_max d'event traité par boucle 

// Serveur HTTP non-bloquant basé sur epoll qui gère clients, requêtes, réponses et CGI.
class Server
{
	private:
	
		std::vector<ServerConfig> _configs; // config parsé (host/port/server_name/error_pages/locations…)
		std::vector<int> _listenSockets; //liste des sockets d'écoute (un par ServerConfig ou par port/interface) (ds run avec EPOLLIN)
		std::map<int, Client> _clients;  // map clientFD - Client, registre de tous les clients connecté + état (Request/Respons, flags)
		std::map<int, size_t> _listenToConfig; // mapping listenFd -> serverIndex! key= listenFd, value index in _configs
		std::map<int, CgiProcess*> _cgiFdMap; // stocker les CGI en cours key stdin ou stdout (pipe), value ptr vers le meme CgiProcess
		std::set<CgiProcess*> _activeCgis;  // contient tous les Cgi atifs du serveur

		Router _router; // ajout de router dans Server! on le construit une seul fois!
		int _epollfd; //fd de l instance epoll ( (créé par epoll_create()). sert a epoll_ctl et epoll_wait

		// Initialise un socket d’écoute non-bloquant à partir d’une configuration serveur.
		int	setupSocket(const ServerConfig& config);

		// Accepte les nouvelles connexions et enregistre les clients dans epoll.
		void handleNewConnection(int listenSocketFd);

		// Lit les données client, parse la requête et prépare la réponse.
		void handleClientData(int clientFd);

		// Envoie la réponse HTTP au client en gérant les envois partiels.
		void handleClientWrite(int clientFd);
		
		// Ferme et nettoie complètement une connexion client.
		void closeClient(int clientFd);
	
		// Lit la sortie d’un CGI et construit la réponse HTTP associée.
		void cgiHandleReadToSever(int fd);
		
		// Écrit les données (body) vers l’entrée d’un CGI en non-bloquant.
		void cgiHandleWriteToCgi(int fd); //

		// fonction pour handleNewClient
		bool configureClientSocket(int clientFd);
		size_t getServerIndex(int listenSocketFd);
		void createAndRegisterClient(int clientFd, size_t serverIndex);
		bool addToEpoll(int clientFd);

		void processEvent(struct epoll_event& event);
   		void handleEventError(int fd);
    	bool isListenSocket(int fd) const;
    	void checkCgiTimeouts();
		void cleanupCgi(CgiProcess* cgi);
		bool setupCgiForClient(int clientFd, Client& client, RouteResult& result, ServerConfig& cfg);
		void processClientRequest(int clientFd, Client& client, ServerConfig& cfg);
		
		public:
		Server(const std::vector<ServerConfig>& config);

		~Server();

		// Configure tous les sockets d’écoute du serveur.
		void init();
		
		// Lance la boucle epoll et distribue les événements aux bons handlers.
		void run();

};


#endif // !SERVER_HPP
