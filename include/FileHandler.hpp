/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   FileHandler.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: lsadikaj <lsadikaj@student.42lausanne.ch>  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/05/11 17:02:10 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/05/13 11:45:01 by lsadikaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef FILEHANDLER_HPP
# define FILEHANDLER_HPP

# include <string>
# include <dirent.h>
# include <sys/stat.h>
# include <fstream>
# include <sstream>
# include <unistd.h>
# include "Parsing.hpp"
# include "RouteResult.hpp"
# include "Request.hpp"
# include "Response.hpp"

class FileHandler
{
	public:
		static Response		handle(const Request &request, const RouteResult &result,
									const ServerConfig &server_config);
									
		static std::string	getMimeType(const std::string &file_path);

	private:
		static Response	handleGet(const std::string &path, const ServerConfig &server_config);

		static Response handlePost(const Request &request, const RouteResult &result,
									const ServerConfig &server_config);

		static Response	handleDelete(const std::string &path, 
									const ServerConfig &server_config);
		
		static Response generateDirectoryListing(const std::string &dir_path, 
									const std::string &uri, const ServerConfig &server_config);		
	
};

#endif