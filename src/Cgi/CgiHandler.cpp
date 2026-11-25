#include "../../include/CgiHandler.hpp"


CgiHandler::CgiHandler() {

}

CgiHandler::~CgiHandler() {

}

// vérifications avant lancement CGI (route, présence interpréteur et droits d exécution)
bool CgiHandler::launch(CgiProcess& process, const Request& request,
                         const RouteResult& route, const ServerConfig& config) const
{
    if (route.action != ROUTE_CGI)
        return false;

    if (route.cgi_interpreter_path.empty()) 
    {
        std::cerr << "CGI error: missing interpreter\n";
        return false;
    }

    const char* cgiPath = route.cgi_interpreter_path.c_str();

    if (access(cgiPath, X_OK) != 0) // est executable?
    {
        std::cerr << "CGI error: cgi executable is not executable: "
                  << cgiPath << std::endl;
        return false;
    }

    return process.executeCgi(request, route, config);
}