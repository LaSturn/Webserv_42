#ifndef CGIEXECUTIONRESULT_HPP
#define CGIEXECUTIONRESULT_HPP

#include <string>

enum CgiResultType
{
    CGI_OK,
    CGI_FORK_FAILED,
    CGI_EXEC_FAILED,
    CGI_TIMEOUT,
    CGI_KILLED,
    CGI_BAD_OUTPUT
};

// Quand le CGI est terminé, il faut transmettre le résultat proprement 
// c est le résultat dur du process CGI
    
struct CgiExecutionResult
{
    int statusCode; // HTTP final 200, 500, 502..
    std::string rawOutput; // sortie brute CGI
    CgiResultType resultType; // etat réel CGI_OK,

    CgiExecutionResult(); // constructeur
};

#endif