#ifndef CGIRESPONSEPARSER_HPP
#define CGIRESPONSEPARSER_HPP

#include "Response.hpp"
#include <map>

class Response;

// Transforme le CGI en HTTP
// buil Response HTTP
// CGI -> HTTP Response
/*
Content-Type: text/html
<html>...</html>
*/

class CgiResponseParser 
{
    private:
        void splitCgiRaw(const std::string& raw, std::string& headers, std::string& body) const;

        std::map<std::string, std::string> parseHeaders(const std::string& headers_part) const;

        std::pair<int, std::string> extractStatus(
                        const std::map<std::string, std::string>& headers) const;
    
        std::vector<std::string> splitIntoLines(const std::string& text) const; // Découpe une chaîne en lignes (supporte \n et \r\n)
        
        std::string trim(const std::string& str) const;

        std::string toLowercase(const std::string& str) const;
    
    public:
        
        Response parseCgiToResponse(const std::string& rawCgiOutput) const;
};


#endif