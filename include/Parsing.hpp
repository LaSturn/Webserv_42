#ifndef PARSING_HPP
#define PARSING_HPP

#include <map>
#include <string>
#include <vector>

struct LocationConfig
{
    // Liste des méthodes HTTP acceptées pour cette route (ex: "GET", "POST", "DELETE").
    std::vector<std::string> methods;

    // Redirection HTTP : un entier pour le code d'état (ex: 301) et une string pour la nouvelle URL.
    std::pair<int, std::string> redirection;

    // Répertoire physique sur le disque où le fichier demandé doit être localisé (ex: "/tmp/www").
    std::string root;

    // Booléen pour activer (true) ou désactiver (false) le listing du répertoire si l'URL est un dossier.
    bool autoindex;

    // Fichier par défaut à servir lorsque la ressource demandée est un répertoire (ex: "index.html").
    std::string default_file;

    // Booléen pour définir si l'upload de fichiers par les clients est autorisé sur cette route.
    bool upload_enabled;

    // Chemin du répertoire où les fichiers uploadés par les clients seront sauvegardés.
    std::string upload_path;

    // Association entre une extension de fichier (ex: ".php") et le chemin de l'exécutable CGI pour l'exécuter.
    std::map<std::string, std::string> cgiExtensions;

    size_t	clientMaxBodySize;

    LocationConfig() : redirection(0, ""), autoindex(false),
                       upload_enabled(false), clientMaxBodySize(0) {}
};

struct ServerConfig
{
    // L'interface réseau (l'adresse IP ou le nom d'hôte, ex: "127.0.0.1") sur laquelle le serveur écoute.
    std::string host;

    // Le port réseau (ex: 8080) sur lequel le serveur écoute.
    int port;

// Liste des noms de domaine du serveur (ex: "monsite.com"), inspiré de la directive server_name de NGINX.
    std::string server_name;

    // Pages d'erreur par défaut, associant un code d'erreur HTTP (ex: 404) au chemin d'un fichier HTML.
    std::map<int, std::string> error_pages; // voir quelle page il faut crer selon le sujet!!! crer au moins une page pour montrer différence avec page error construite automatiquement

    // Taille maximale autorisée en octets pour le corps (body) des requêtes des clients.
    size_t clientMaxBodySize;

    // Règles spécifiques configurées pour différentes URL/routes de ce serveur (ex: clé = "/upload", valeur = config).
    std::map<std::string, LocationConfig> locations;
};


enum tokenType
{
	TOK_SERVER, TOK_LISTEN, TOK_SERVERNAME, TOK_CLIENT_MAX_BODY_SIZE,
	TOK_ERRORPAGE, TOK_LOCATION, TOK_ALLOWMETHODS, TOK_ROOT, TOK_INDEX, TOK_AUTOINDEX,
	TOK_UPLOADENABLE, TOK_UPLOADSTORE, TOK_RETURN, TOK_CGIEXT, TOK_UNKNOWN
};

class Config
{
    private:
        // La liste complète de tous les blocs serveurs définis dans le fichier .conf.
        std::vector<ServerConfig> _servers;
		//std::map<std::string, tokenType> _tokenMap; a elnverr pas utilisé
		
        
    public:
        // La méthode pour lire le fichier texte et remplir le vecteur 'servers' ci-dessus.
        void parse(const std::string& filename);
		std::vector<ServerConfig> getserv();
};

#endif
