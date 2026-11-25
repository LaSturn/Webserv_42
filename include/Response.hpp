#ifndef RESPONSE_HPP
#define RESPONSE_HPP

#include <map>
#include <string>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

#include "Parsing.hpp"
#include "Request.hpp"
#include "RouteResult.hpp"
#include "Router.hpp"


class Response
{
public:
	Response(); 
	~Response();

	//Setters
	void setStatus(int code);
	void setHeader(const std::string& key, const std::string& value); // Exemple: response.setHeader("Content-Type", "text/html");
	void setBody(const std::string& content); 
	void setStatusFromCgi(int code, const std::string& message); // pour status code de CGI qui est prioritaire

	// getters
	int getStatusCode() const; 
	const std::map<std::string, std::string>& getHeaders() const; 
	const std::string& getBody() const; 
	const std::string& getRaw() const; // Renvoie la chaine complète de la réponse HTTP serialisé (headers + body) prête à être envoyé au client
	
	void build(); // Construit et sérialise la réponse HTTP compète (status, headers, body) dans la chanie _raw
	static Response buildError(int code, const ServerConfig& serverConfig); // Constuire error (3 chemins possible)
	std::string getNextChunk(size_t maxSize) const; // Renvoie le prochain segment (chunk) de la réponse à envoyer
	void addBytesSent(size_t n); // Met à jour le compteur d'octets déjà envoyé au client 
	bool isFullySent() const; // Flag: tout envoyé au Client?
	bool shouldKeepAlive(const Request& request) const; // Flag: garder connection?
	
	//utilse
	static std::string capitalizeHeader(const std::string& key); // content-length -> Content-Length
	static std::string getStatusMessage(int code);

private:
	int										_statusCode; 		// code ex.  200 ou 404
	std::string								_status_message; 	// message associé au code 200 -> "OK"
	std::map<std::string, std::string>		_headers; 			// map des headers 
	std::string 							_body; 				// contenu de Response
	std::string								_raw; 				// la réponse http complete sérialisée, produite par build()
	size_t									_bytesSent; 		// le nombre d'octets de _raw déjà envoyé au client

};

#endif