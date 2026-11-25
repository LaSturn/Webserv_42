#include "Response.hpp"              
 
static std::string generateDefaultErrorPage(int code);
static std::string loadErrorPage(int code, const ServerConfig& config);


Response::Response()
	: _statusCode(200),
	  _status_message("OK"),
	  _headers(),
	  _body(),
	  _raw(),
	  _bytesSent(0)
{ }

Response::~Response() { }

// transformer objet Response en chaien HTTP prête à être envoyé sur le réseau par chunks -> _raw 
void Response::build() 
{
// Préparation:
	std::ostringstream	oss; // flux temp.

	_raw.clear();
	_bytesSent = 0;

	// CAS sans body
	// 1xx (informationnel) / 204 (No Content) / 304 (Not Modified) → pas de body
	if ((_statusCode >=100 && _statusCode <200) || _statusCode == 204 || _statusCode == 304)
	{
		_body.clear();
	}

	// headers sécurité HTTP
	// Content-Length : recalculé
	{
		std::ostringstream contentLength;
		contentLength << _body.size();
		_headers["Content-Length"] = contentLength.str();
	}
	
	// connection: close par défaut (sécurité)
		// si keep-alive est souhaité, shouldKeepAlive() modifiera plus tard
	if (_headers.find("Connection") == _headers.end())
	{
		_headers["Connection"] = "close";
	}
	
// Construction:
	//construire la status line 
	oss << "HTTP/1.1 " << _statusCode << " " << _status_message << "\r\n";

	// ajouter tous les headers: Key: Value\r\n
	for (std::map<std::string, std::string>::const_iterator it = _headers.begin(); it != _headers.end(); ++it)
	{
		oss << it->first << ": " << it->second << "\r\n";
	}

	// spéarateur header et body
	oss << "\r\n";

	// ajouter le body
	oss << _body;

	_raw = oss.str();
}

std::string Response::getStatusMessage(int code) {
	switch (code) {
		case 200: return "OK";
		case 201: return "Created";
		case 204: return "No Content";
		case 301: return "Moved Permanently";
		case 302: return "Found";
		case 400: return "Bad Request";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 413: return "Payload Too Large";
		case 500: return "Internal Server Error";
		case 502: return "Bad Gateway";
		case 504: return "Gateway Timeout";
		default:  return "Unknown";
	}
}


// But: Retourne le prochain morceau (chunk) de la réponse à envoyer, ou "" si tout déja envoyé
	// maxSize = taille maximale du chunk (taille du buffer send)
	// bytesLeft = nombre restant de bytes à envoyer effectivement
	// bytesSent = nombre de bytes (cumul) effectivement envoyé
std::string Response::getNextChunk(size_t maxSize) const 
{
	// CAS 1:
	if (_bytesSent >= _raw.size())
		return "";

	// CAS 2:
	size_t bytesLeft = _raw.size() - _bytesSent;

	size_t bytesToSend = std::min(maxSize, bytesLeft); // pas dépasser la fin du buffer

	// extraire le chunk depuis la pos actuelle (_bytesSent)
	return (_raw.substr(_bytesSent, bytesToSend)); 
}

// But: met a jour le nbr d octets effectivement envoyé par send()
	// n : nbr d octet que send() a résussi à envoyer (valeur retour de send!)
void Response::addBytesSent(size_t n)
{
	// cas 1 : envoi dépassse la taille totale de la réponse ! ne devrait pas arriver!
		// sécurité -> on bloque
	if (_bytesSent + n > _raw.size())
		_bytesSent = _raw.size(); // déja tout envoyé
	
	// cas 2: envoi normal
	else    
		_bytesSent += n; // avance le compteur
}

// but: vérifier si toute la rép. a été envoyée au client
bool Response::isFullySent() const
{
	return (_bytesSent >= _raw.size());
}

// but: décider si connection doit rester ouverte (keep-alive) ou on la ferme
	// basé sur la version HTTP et header "connection" de la requete
bool Response::shouldKeepAlive(const Request& request) const {
	
	std::string connection = request.getHeader("connection");
	std::string version = request.getVersion();

	// HTTP/1.1 : keep-alive par défaut
	if (version == "HTTP/1.1")
	{
		if (connection == "close") // sauf si client demande explicitement close!
			return false;
		return true;
	}

	// HTTP/1.0 : fermeture par défaut
	else if (version == "HTTP/1.0")
	{
		if (connection == "keep-alive") // sauf si client veux keep-alive
			return true;
		return false;
	}

	// version inconnue -> fermer (sécutitaire)
	return false;
}

// But: Génère une page d'erreur HTML par défaut
static std::string generateDefaultErrorPage(int code)
{
	std::string statusMsg = Response::getStatusMessage(code);
	
	std::ostringstream oss;
	oss << code;
	std::string statusCodeStr = oss.str();
	
	std::string fullTitle = statusCodeStr + " " + statusMsg;
	
	return "<!DOCTYPE html>\n"
		   "<html>\n"
		   "<head>\n"
		   "    <title>" + fullTitle + "</title>\n"
		   "</head>\n"
		   "<body>\n"
		   "    <h1>" + fullTitle + "</h1>\n"
		   "    <p>An error occurred while processing your request.</p>\n"
		   "</body>\n"
		   "</html>";
}

// But: Charge une page d'erreur personnalisée depuis un fichier
static std::string loadErrorPage(int code, const ServerConfig& config)
{
	// 1. Chercher la page d'erreur dans la config
	std::map<int, std::string>::const_iterator it = config.error_pages.find(code);
	if (it == config.error_pages.end() || it->second.empty())
		return ""; // CAS pas de page -> generateDefaultErrorPage
	
	// 2. Récupérer le root de la location "/"
	std::map<std::string, LocationConfig>::const_iterator loc = config.locations.find("/");
	if (loc == config.locations.end() || loc->second.root.empty())
		return ""; // CAS pas de page -> generateDefaultErrorPage
	
	// 3. Construire le chemin complet
	std::string root = loc->second.root;      // ex: "/tmp/www/html"
	std::string errorPath = it->second;       // ex: "/erreurs/404.html"
	std::string fullPath = root + errorPath;  // ex: "/tmp/www/html/erreurs/404.html"
	
	// 4. Lire le fichier
	std::ifstream file(fullPath.c_str());
	if (!file)
		return "";
	
	std::ostringstream ss;
	ss << file.rdbuf();
	return ss.str();
}

// But: faire la réponse en cas d erreur
Response Response::buildError(int code, const ServerConfig& serverConfig )
{
	Response res;
	res.setStatus(code);
	res.setHeader("Content-Type", "text/html; charset=UTF-8"); 

	// seulement page perso 
	std::string body = loadErrorPage(code, serverConfig);

	// Fallback si pas de page perso ou fichier introuvable ou configuration fausse
	if (body.empty())
		body = generateDefaultErrorPage(code);

	res.setBody(body);
	res.build();
	return res;
}

// version sépciale pour CGI
	// CGI peut envoyer des msg perso 
void Response::setStatusFromCgi(int code, const std::string& message)
{
	_statusCode = code; // toujour utiliser le code num

	// si CGI a founi un message perso -> le garde
	if (!message.empty())
		_status_message = message;
	
	// sinon, utilise msg par défaut du code    
	else   
		_status_message = getStatusMessage(code);
}

// But: Transforme une clé de header en format "Capitalized" où chaque mot commence par une majuscule. "content-type" ->"Content-Type"
std::string Response::capitalizeHeader(const std::string& key) 
{
	std::string out;
	bool cap = true;

	for (size_t i = 0; i < key.size(); ++i)
	{
		unsigned char c  = static_cast<unsigned char>(key[i]);

		if (cap)
			out += static_cast<char>(std::toupper(c));
		
		else
			out += static_cast<char>(std::tolower(c));

		cap = (key[i] == '-');
	}
	return out;
}

void Response::setStatus(int code)
{
	_statusCode = code;
	_status_message = getStatusMessage(code);
}

void Response::setHeader(const std::string& key, const std::string& value)
{
	_headers[key] = value;
}

void Response::setBody(const std::string& content)
{
	_body = content;
}

const std::string& Response::getRaw() const {
	return _raw;
}

const std::map<std::string, std::string>& Response::getHeaders() const {
	return _headers;
}

const std::string& Response::getBody() const {
	return _body;
}

int Response::getStatusCode() const
{
	return _statusCode;
}
