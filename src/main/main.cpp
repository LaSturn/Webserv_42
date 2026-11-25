
#include "../../include/Parsing.hpp"
#include "../../include/Server.hpp"
#include "../../include/ConfigValidator.hpp"
#include <exception>
#include <iostream>
#include <string>

volatile sig_atomic_t g_running = 1;

void handleSigint(int)
{
    g_running = 0;
}

int main(int argc, char **argv)
{
	std::string configPath = "eval.conf"; // fichier a modifier
	if (argc > 2)
	{
		std::cerr << "Usage: " << argv[0] << " [configuration file]" << std::endl;
		return 1;
	}
	if (argc == 2)
		configPath = argv[1];

	try
	{
		signal(SIGINT, handleSigint);
		
		Config config;
		config.parse(configPath);
		std::vector<ServerConfig> servers = config.getserv();
		if (servers.empty())
		{
			std::cerr << "No server block found in config: " << configPath << std::endl;
			return 1;
		}

		// pas sur car peut avoir meme port 8080, mais deux configs différentes.!!!!
		validateConfig(servers); // pour valider les ip pas avoir doublons

		Server server(servers);
		server.init();
		server.run();
	}
	catch (const std::exception &e)
	{
		std::cerr << "Fatal error: " << e.what() << std::endl;
		return 1;
	}

	return 0;
}

