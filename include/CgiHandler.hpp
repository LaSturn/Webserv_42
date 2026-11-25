#ifndef CGIHANDLER_HPP
#define CGIHANDLER_HPP

class Request;
class RouteResult;
class CgiProcess;

#include <iostream>
#include <sys/stat.h>
#include <unistd.h>
#include "CgiProcess.hpp"
#include "RouteResult.hpp"
#include "Request.hpp"
#include "Parsing.hpp"

class CgiHandler
{

	public:
		CgiHandler();
		~CgiHandler();

			bool launch(CgiProcess& process, const Request& request, const RouteResult& route, const ServerConfig& config) const;

};

#endif
