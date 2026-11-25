#include "../../include/Parsing.hpp"
#include <cstddef>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <fcntl.h>
#include <iostream>
#include <cstdlib>


/*
* server {
    # Configuration globale du serveur
    listen 127.0.0.1:8080;
    server_name monsite.com;
    client_max_body_size 1000000;
    error_page 404 /erreurs/404.html;
    error_page 500 /erreurs/500.html;

    # Route classique (pour servir des pages web)
    location / {
        allow_methods GET;
        root /var/www/html;
        index index.html;
        autoindex off;
    }

    # Route pour l'upload de fichiers
    location /upload {
        allow_methods GET POST DELETE;
        root /var/www/data;
        upload_enable on;
        upload_store /var/www/data/uploads;
    }

    # Route avec redirection
    location /vieux-site {
        return 301 /;
    }

    # Route pour exécuter des scripts (CGI)
    location /scripts {
        allow_methods GET POST;
        root /var/www/cgi-bin;
        cgi_ext .php /usr/bin/php-cgi;
        cgi_ext .py /usr/bin/python3;
    }
}

//retourne une string sans espace ni au debut ni a la fin
std::string trim(const std::string& str)
{
	size_t first = str.find_first_not_of(" \t\r\n"); // trouve le premier char qui n est pas dans la liste des espace specifié en parametre
	if(first == std::string::npos)
		return ("");
	size_t last = str.find_last_not_of(" \t\r\n");
	return str.substr(first,(last - first + 1)); // pareil mais dernier char
}
//skip les coms puis trim la ligne meme si pas de com 
std::string trimComs(std::string line)
{
	size_t comPos = line.find('#');
	if(comPos != std::string::npos)
		line = line.substr(0, comPos);
	line = trim(line);
	return line;
}
*/




std::vector<ServerConfig> Config::getserv() {return _servers;}


std::map<std::string, tokenType> initmap()
{
	std::map<std::string, tokenType> map;
	map["server"] = TOK_SERVER; map["listen"] = TOK_LISTEN; map["server_name"] = TOK_SERVERNAME;
	map["client_max_body_size"] = TOK_CLIENT_MAX_BODY_SIZE; map["error_page"] = TOK_ERRORPAGE;
	map["location"] = TOK_LOCATION; map["allow_methods"] = TOK_ALLOWMETHODS; map["root"] = TOK_ROOT;
	map["index"] = TOK_INDEX; map["autoindex"] = TOK_AUTOINDEX; map["upload_enable"] = TOK_UPLOADENABLE;
	map["upload_store"] = TOK_UPLOADSTORE; map["return"] = TOK_RETURN, map["cgi_ext"] = TOK_CGIEXT;

	return map;
}

void parse_server_token(bool& inServ, std::ifstream& file)
{
	if(inServ)
		return; //erreur serv imbriqué interdit !!!
	std::string nextToken;
	file >> nextToken;
	if(nextToken != "{")
		return ; //erreur nextToken n est pas '{'

	
	inServ = true;
}

void parse_listen_token(bool inServ, std::ifstream& file, ServerConfig& currentServ)
{
	if(!inServ)
		return; //erreur: doit etre dans un serv !!

	std::string listenVal;
	file >> listenVal;
	if(listenVal[listenVal.length() - 1] != ';')
		return; // erreur doit finir par ';'
	listenVal = listenVal.substr(0, listenVal.length() - 1);

	size_t colonPos = listenVal.find(':');
	if(colonPos != std::string::npos)
	{
		//FORMAT IP:PORT
		currentServ.host = listenVal.substr(0, colonPos);
		std::string portstr = listenVal.substr(colonPos + 1);
		currentServ.port = std::atoi(portstr.c_str());
	}
	else
	{
		//FORMAT PORT
		currentServ.host = "0.0.0.0";
		currentServ.port = std::atoi(listenVal.c_str());
	}
}

void parse_servername_token(bool inServ, std::ifstream& file, ServerConfig& currentServ)
{
	if(!inServ)
		return; // erreur: doit etre dans un serv
	std::string nameServstr;
	file >> nameServstr;
	if(nameServstr[nameServstr.length() - 1] != ';')
		return; // erreur doit finir par ';'
	nameServstr = nameServstr.substr(0, nameServstr.length() - 1);
	currentServ.server_name = nameServstr;
}

void parse_clientMax_token(bool inServ, bool inLoc,  std::ifstream& file, ServerConfig& currentServ,
				LocationConfig& currentLoca)
{
	if(!inServ)
		return; //erreur doit etre dans un serv
	std::string maxVal;
	file >> maxVal;
	if(maxVal[maxVal.length() - 1] != ';')
		return; // erreur: doit finir par ';'
	maxVal = maxVal.substr(0,maxVal.length() - 1);
	/*
	currentServ.clientMaxBodySize = std::atoi(maxVal.c_str());
	*/
	if (inLoc)
        	currentLoca.clientMaxBodySize = std::strtoul(maxVal.c_str(), NULL, 10);
   	 else
        	currentServ.clientMaxBodySize = std::strtoul(maxVal.c_str(), NULL, 10);
}

void parse_errorpage_token(bool& inServ, std::ifstream& file, ServerConfig& currentServ)
{
	if(!inServ)
		return; //erruer doit etre dans un serv
	std::string codeVal;
	std::string pathVal;
	file >> codeVal >> pathVal;
	if(pathVal[pathVal.length() - 1] != ';')
		return; //erreur doit finir par ';'
	pathVal = pathVal.substr(0, pathVal.length() - 1);
	currentServ.error_pages[std::atoi(codeVal.c_str())] = pathVal;
}

void parse_location_token(bool inServ, bool& inLoc, std::string& locKey, std::ifstream& file)
{
	if(!inServ || inLoc)
		return; // erreur: n est pas dans un serv ou est deja dans une location
	std::string nextTok;
	file >> locKey >> nextTok;
	if(nextTok != "{")
		return; // erreur ne comment pas le bloc par '{'
	inLoc = true;
}

void parse_allowMethod_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string method;
	while(file >> method)
	{
		if(method[method.length() - 1] == ';')
		{
				currentLoca.methods.push_back(method.substr(0, method.length() - 1));
				break;
		}

		// ajouter vérification ; avant! 
		else
			currentLoca.methods.push_back(method);
	}
}

void parse_root_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string rootVal;
	file >> rootVal;
	if(rootVal[rootVal.length() - 1] != ';')
		return;
	currentLoca.root = rootVal.substr(0, rootVal.length() - 1);
}

void parse_index_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string indexVal;
	file >> indexVal;
	if(indexVal[indexVal.length() - 1] != ';')
		return;
	currentLoca.default_file = indexVal.substr(0, indexVal.length() - 1);
}

void parse_autoindex_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string autoVal;
	file >> autoVal;
	if(autoVal[autoVal.length() - 1] != ';')
		return;
	autoVal = autoVal.substr(0, autoVal.length() - 1);
	if(autoVal == "on")
		currentLoca.autoindex = true;
	else
		currentLoca.autoindex = false;
}

void parse_uploadenable_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string upEnabVal;
	file >> upEnabVal;
	if(upEnabVal[upEnabVal.length() - 1] != ';')
		return;
	upEnabVal = upEnabVal.substr(0, upEnabVal.length() - 1);
	if(upEnabVal == "on")
		currentLoca.upload_enabled = true;
	else
		currentLoca.upload_enabled = false;
}

void parse_uploadstore_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string upStoreVal;
	file >> upStoreVal;
	if(upStoreVal[upStoreVal.length() - 1] != ';')
		return;
	currentLoca.upload_path = upStoreVal.substr(0, upStoreVal.length() - 1);
}

void parse_return_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string retVal;
	std::string retPathVal;
	file >> retVal >> retPathVal;
	if(retPathVal[retPathVal.length() - 1] != ';')
		return;
	currentLoca.redirection.first = std::atoi(retVal.c_str());
	currentLoca.redirection.second = retPathVal.substr(0, retPathVal.length() - 1);
}

void parse_cgiext_token(bool inServ, bool inLoc, std::ifstream& file, LocationConfig& currentLoca)
{
	if(!inServ || !inLoc)
		return;
	std::string cgiKey;
	std::string cgiPath;
	file >> cgiKey >> cgiPath;
	if(cgiPath[cgiPath.length() - 1] != ';')
		return;
	currentLoca.cgiExtensions[cgiKey] = cgiPath.substr(0, cgiPath.length() - 1);
}

void Config::parse(const std::string& filename)
{
	std::ifstream file(filename.c_str());

	if(!file.is_open())
	// ici mieux lancerr un exception
		return; //erreur d ouverture de fichier 

	std::string token;
	bool inServ = false;
	bool inLoc = false;
	ServerConfig currentServ;
	LocationConfig currentLoca; // initialisation ici
	std::string locKey;

	
	std::map<std::string, tokenType> tokenMap = initmap(); // ajouter au constructeur
	while(file >> token)
	{
		if(token[0] == '#')
		{
			std::string com;
			std::getline(file, com);
			continue;
		}

		tokenType currentType = TOK_UNKNOWN;
		if(tokenMap.find(token) != tokenMap.end())
			currentType = tokenMap[token];

		switch(currentType)
		{
			case TOK_SERVER:
			{
				parse_server_token(inServ, file);
				break;
			}
			case TOK_LISTEN:
			{
				parse_listen_token(inServ, file, currentServ);
				break;
			}
			case TOK_SERVERNAME:
			{
				parse_servername_token(inServ, file, currentServ);
				break;
			}
			case TOK_CLIENT_MAX_BODY_SIZE:
			{
				parse_clientMax_token(inServ, inLoc, file, currentServ, currentLoca);
				break;
			}
			case TOK_ERRORPAGE:
			{
				parse_errorpage_token(inServ, file, currentServ);
				break;
			}
			case TOK_LOCATION:
			{
				parse_location_token(inServ, inLoc, locKey, file);
				break;
			}
			case TOK_ALLOWMETHODS:
			{
				parse_allowMethod_token(inServ, inLoc, file,currentLoca);
				break;
			}
			case TOK_ROOT:
			{
				parse_root_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_INDEX:
			{
				parse_index_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_AUTOINDEX:
			{
				parse_autoindex_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_UPLOADENABLE:
			{
				parse_uploadenable_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_UPLOADSTORE:
			{
				parse_uploadstore_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_RETURN:
			{
				parse_return_token(inServ, inLoc, file, currentLoca);
				break;
			}
			case TOK_CGIEXT:
			{
				parse_cgiext_token(inServ, inLoc, file, currentLoca);
				break;
			}
			default:
				if (token == "}") 
				 {
					if (inLoc) 
					{
						// On ferme une location : on la sauvegarde dans le serveur actuel
						currentServ.locations[locKey] = currentLoca;
						inLoc = false;
						locKey  = std::string();          // reset la clé aussi
    					currentLoca = LocationConfig();      // reset location
					} 
					else if (inServ) 
					{
						// On ferme un serveur : on le sauvegarde dans la liste globale
						this->_servers.push_back(currentServ);
						inServ = false;
						currentServ = ServerConfig();        // reset serveur
					} 
					else 
					{
						throw std::runtime_error("Erreur : '}' inattendu.");
					}
					continue; // On passe au token suivant
				}
				break;
		}
	}
	
}

