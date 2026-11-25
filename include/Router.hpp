/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   router.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: lsadikaj <lsadikaj@student.42lausanne.ch>  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/04/09 14:15:48 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/05/11 16:54:37 by lsadikaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef ROUTER_HPP
# define ROUTER_HPP

# include <string>
# include "Parsing.hpp"
# include "Request.hpp"
# include "RouteResult.hpp"
# include <algorithm>
# include <sstream>
# include <sys/stat.h>



class Router
{
	public:
		RouteResult	resolve(const Request &request,
								const ServerConfig &server_config) const;

	private:
		std::pair<const LocationConfig*, std::string> findBestLocation(
    									const std::string &uri,
    									const ServerConfig &server_config) const;
		
		bool					isMethodAllowed(const std::string &method,
									const LocationConfig &location) const;
		
		std::string buildFilesystemPath(const std::string &uri,
                                	const LocationConfig &location,
                                 	const std::string &loc_path) const;
									
		std::string				normalizePath(const std::string &path) const;
		
		bool					isDirectory(const std::string &path) const;

		bool					fileExists(const std::string &path) const;
		
		bool					hasRedirection(const LocationConfig &location) const;
	
		
};

#endif