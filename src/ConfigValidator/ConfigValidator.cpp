#include "../../include/ConfigValidator.hpp"

/**
 * @brief Validate server configuration to prevent port conflicts.
 *
 * Ensures that each ServerConfig uses a unique port and that all ports are valid.
 * Throws std::runtime_error if a conflict or invalid configuration is detected.
 *
 * @param servers Vector of parsed ServerConfig structures.
 */
void validateConfig(const std::vector<ServerConfig>& servers)
{
    std::set<int> usedPorts;

    for (size_t i = 0; i < servers.size(); i++)
    {
        int port = servers[i].port;

        if (port <= 0)
        {
            throw  std::runtime_error("Config error: missing or invalid port");
        }

        if (usedPorts.find(port) != usedPorts.end())
        {
            std::ostringstream oss;
            oss << "Config error: port " << port << " defined multiple times";
            throw std::runtime_error(oss.str());
        }

        usedPorts.insert(port);
    }
}