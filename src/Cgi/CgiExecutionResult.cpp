#include "../../include/CgiProcess.hpp"
#include "../../include/CgiExecutionResult.hpp"

// but: constructeur de la struct CgiExecutionResult! 
// (DTO) objet de transfert: sert a transpoter le resulat du CGI depuis Process vers le Server
CgiExecutionResult::CgiExecutionResult()
    : statusCode(0), rawOutput("") , resultType(CGI_OK)
{ }