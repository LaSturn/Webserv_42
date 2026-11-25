#include "../../include/CgiResponseParser.hpp"
#include "../../include/Response.hpp"
#include <cctype>
#include  <algorithm>
#include  <iostream>

/*
But: passer de sortier burte du cgi a réponse HTTP valide (objet: Response)

Script Python produit :
"Content-Type: text/html\n\n<html>Hello</html>"

Le client attend :
"HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n<html>Hello</html>"
*/

// chef d orchestre: qui construit Response
Response CgiResponseParser::parseCgiToResponse(const std::string& rawCgiOutput) const
{
    std::string headers_part;
    std::string body_part;

    // Sépare headers et body
    splitCgiRaw(rawCgiOutput, headers_part, body_part);

    // DEBUG

    // Parse les headers en map
    std::map<std::string, std::string> headers = parseHeaders(headers_part);

    // Extrait le status 
    std::pair<int, std::string> status = extractStatus(headers);
    
    
    // construire la Reponse
    Response resCgi; // 

    resCgi.setStatusFromCgi(status.first, status.second);

    // si absent
    if (headers.find("content-type") == headers.end())
        headers["content-type"] = "text/plain";

    // Mettre les headers dans Response (sauf "status")
    for (std::map<std::string, std::string>::iterator it = headers.begin(); it != headers.end(); it++)
    {
        if (it->first != "status") // on exclus status (traité en amont)
            resCgi.setHeader(Response::capitalizeHeader(it->first), it->second);
    }
    resCgi.setBody(body_part);
    resCgi.build();

    return resCgi; //Respons: pret a l envoi
}

// sépare headers / body (coupe la sortie brute en deux parties)
void    CgiResponseParser::splitCgiRaw(const std::string& raw, std::string& headers, std::string& body) const
{
    // split headers / body
    size_t pos = raw.find("\r\n\r\n"); // essaie format propre (format standard)

    // pour gérer les deux cas possible "\r\n\r\n" ou "\n\n"
    size_t separatorLength = 4;

    // Sinon accepte le format Unix (\n\n)
    if (pos == std::string::npos) 
    {
        pos = raw.find("\n\n"); // (format spécial pour python)
        separatorLength = 2;
    }

    // cas 1: headers + body (séparateur trouvé)
    if (pos != std::string::npos)
    {
        headers = raw.substr(0, pos);  // "Status: 404 Not Found\r\nContent-Type: text/html"
        body = raw.substr(pos + separatorLength); // "<h1>Not found</h1>"
        return;
    }

    // cas 2: pas de headers du tout -> body only  (pas de séparateur!)
    headers.clear(); 
    body = raw;
}

// transforme headers en map (transforme la string headers en map clé/valeur )
/*
"Status: 404 Not Found\r\nContent-Type: text/html\r\nContent-Length: 42\r\n"

headers["status"] = "404 Not Found";
headers["content-type"] = "text/html";
headers["content-length"] = "42";
*/
std::map<std::string, std::string> CgiResponseParser::parseHeaders(const std::string& headers_part) const
{
    std::map<std::string, std::string> headers;

    // Découper la chaîne en linges
    std::vector<std::string> linesVect = splitIntoLines(headers_part);

    for (size_t i = 0; i < linesVect.size(); ++i)
    {
        std::string line = trim(linesVect[i]);
        
        if (line.empty())
            continue; 

        // Trouver la séparation clé/valeur
        size_t colonPos = line.find(':');
        if (colonPos == std::string::npos)
            continue; 

        // Extraire clé et valeur
        std::string key = trim(line.substr(0, colonPos));
        std::string value = trim(line.substr(colonPos +1));

        // Normaliser la clé en miniscule
        key = toLowercase(key);

        // Stocker dans la map
        headers[key] = value; // remarque pas toLowercase pour value (value = "https://Example.com/Page" urls sensible a la cassse! idem MIME aussi)
    }
    
    return headers;
}

std::vector<std::string> CgiResponseParser::splitIntoLines(const std::string& text) const
{
    std::vector<std::string> linesVect;
    size_t start = 0;
    size_t end = 0;

    // traiter ligne par ligne
    while (end < text.size())
    {
        end = text.find('\n', start);

        if (end == std::string::npos) // fin du header sans \n!
            end = text.size();

        // Extraire la ligne (sans le \n)
        std::string line = text.substr(start, end - start);

        // Enlever le \r éventuel en fin de ligne
            // text = "Content-Type: text/html\r\nContent-Length: 42\r\n"
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);

        linesVect.push_back(line);
        start = end + 1; // +1 pour pointer sur la ligne suivante (après \n)!
    } 
    return linesVect;
}

// Enlève les espaces au début et à la fin
std::string CgiResponseParser::trim(const std::string& str) const
{
    size_t start = str.find_first_not_of(" \t\r");
    if (start == std::string::npos)
        return ("");

    size_t end = str.find_last_not_of(" \t\r");

    int length = end - start + 1;

    return (str.substr(start, length));
}

// Convertit une chaîne en minuscules
    // pour gérer les différent type de format d entrée!!! -> sera nouveau standardisé ensuite en format "Capitalized" dans Response
std::string CgiResponseParser::toLowercase(const std::string& str) const
{
    std::string result = str;

    for (size_t i = 0; i < result.size(); ++i)
    {
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));
    }

    return result;
}

// Extraire le code HTTP et le message depuis les en-têtes du CGI.
std::pair<int, std::string> CgiResponseParser::extractStatus(const std::map<std::string, std::string>& headers) const
{
    // chercher le header "status" dans la map (print("Status: 404 Not Found"))
    std::map<std::string, std::string>::const_iterator it = headers.find("status");

    // Pas de status -> 200 par défaut
    if (it == headers.end())
        return std::make_pair(200, "");

    // status trouvé -> récupérer la ligne
    const std::string& line = it->second; // line = "404 Not Found"

    // chercher expace qui sépare code et msg
    size_t space = line.find(' ');

    //Cas sans espace (juste le code)
    if (space == std::string::npos)
        return std::make_pair(atoi(line.c_str()), ""); // line = "404" → (404, "")

    // Extraire le code (avant l'espace)
    int code = atoi(line.substr(0, space).c_str()); // 404
    if (code <= 0)
        code = 200;

    // Extraire le message (après l'espace)
    std::string msg = line.substr(space + 1); // line.substr(4) = "Not Found"

    return std::make_pair(code, msg);  // pair {404, "Not Found"}
}