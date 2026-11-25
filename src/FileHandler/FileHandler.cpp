/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   FileHandler.cpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: lsadikaj <lsadikaj@student.42lausanne.ch>  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/05/11 17:14:02 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/06/28 18:00:54 by lsadikaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "FileHandler.hpp"

// Dispatches the resolved route to the matching handler
Response	FileHandler::handle(const Request &request, const RouteResult &result,
									const ServerConfig &server_config)
{
	if (result.action == ROUTE_AUTOINDEX)
		return (generateDirectoryListing(result.filesystem_path, result.uri,
											server_config));
	
	if (result.action == ROUTE_UPLOAD)
		return (handlePost(request, result, server_config));
	
	if (result.action == ROUTE_DELETE)
		return (handleDelete(result.filesystem_path, server_config));

	if (result.action == ROUTE_STATIC)
		return (handleGet(result.filesystem_path, server_config));
	
	if (result.action == ROUTE_REDIRECT)
	{
		Response	res;
		res.setStatus(result.status_code);
		res.setHeader("Location", result.redirect_url);
		res.setBody("");
		res.build();
		return (res);
	}
	return (Response::buildError(500, server_config));
}

// Maps a file extension to its MIME type for the Content-Type header
std::string	FileHandler::getMimeType(const std::string &file_path)
{
	size_t	dot_pos = file_path.rfind('.');
	if (dot_pos == std::string::npos)
		return ("application/octet-stream");
	
	std::string	ext = file_path.substr(dot_pos);
	
	if (ext == ".html" || ext == ".htm")
		return ("text/html; charset=UTF-8");
	if (ext == ".css")
		return ("text/css");
	if (ext == ".js")
		return ("application/javascript");
	if (ext == ".json")
		return ("application/json");
	if (ext == ".jpg" || ext == ".jpeg")
		return ("image/jpeg");
	if (ext == ".png")
		return ("image/png");
	if (ext == ".gif")
		return ("image/gif");
	if (ext == ".ico")
		return ("image/x-icon");
	if (ext == ".pdf")
		return ("application/pdf");
	if (ext == ".txt")
		return ("text/plain; charset=UTF-8");
	if (ext == ".mp4")
		return ("video/mp4");
	if (ext == ".mp3")
		return ("audio/mpeg");
	
	return ("application/octet-stream");
}

// Reads a static file from disk and builds a 200 response (403 if it cannot be opened)
Response	FileHandler::handleGet(const std::string &path, 
									const ServerConfig &server_config)
{
	std::ifstream	file(path.c_str(), std::ios::binary);
	if (!file.is_open())
		return (Response::buildError(403, server_config));
	
	std::ostringstream	oss;
	oss << file.rdbuf();
	std::string	content = oss.str();
	file.close();

	Response	res;
	res.setStatus(200);
	res.setHeader("Content-Type", getMimeType(path));
	res.setBody(content);
	res.build();
	return (res);
}

// Writes the request body to the upload directory and returns 201 Created
Response	FileHandler::handlePost(const Request &request, const RouteResult &result,
									const ServerConfig &server_config)
{
	std::string	filename = (result.uri.substr(result.uri.rfind('/') + 1));
	if (filename.empty())
		filename = "upload";
	
	std::string	dest_path = result.upload_path + "/" + filename;
	
	std::ofstream	outfile(dest_path.c_str(), std::ios::binary);
	if (!outfile.is_open())
		return (Response::buildError(500, server_config));
	
	const std::string	&body = request.getBody();
	outfile.write(body.c_str(), body.size());
	outfile.close();

	Response	res;
	res.setStatus(201);
	res.setBody("");
	res.build();
	return (res);
}

// Removes the target file from disk and returns 204 No Content (403 on failure)
Response	FileHandler::handleDelete(const std::string &path,
										const ServerConfig &server_config)
{
	if (unlink(path.c_str()) != 0)
		return (Response::buildError(403, server_config));
	
	Response	res;
	res.setStatus(204);
	res.build();
	return (res);
}

// Generates an HTML directory listing for autoindex and returns it as a 200 response
Response	FileHandler::generateDirectoryListing(const std::string &dir_path,
						const std::string &uri, const ServerConfig &server_config)
{
	DIR	*dir = opendir(dir_path.c_str());
	if (dir == NULL)
		return (Response::buildError(403, server_config));
	
	std::ostringstream	html;
	html << "<html><head><title>Index of " << uri << "</title></head><body>";
	html << "<h1>Index of " << uri << "</h1><hr><pre>";

	if (uri != "/")
		html << "<a href=\"../\">../</a>\n";

	struct dirent	*entry;
	while ((entry = readdir(dir)) != NULL)
	{
		std::string	name = entry->d_name;

		if (name == "." || name == "..")
			continue ;
		
		std::string	full_path = dir_path + "/" + name;
		struct stat	info;
		bool	is_dir = (stat(full_path.c_str(), &info) == 0 && S_ISDIR(info.st_mode));

		if (is_dir)
			html << "<a href=\"" << name << "/\">" << name << "/</a>\n";
		else
		{
			html << "<a href=\"" << name << "\">" << name << "</a>"
				 << "\t" << info.st_size << " bytes\n";
		}
	}

	closedir(dir);
	
	html << "</pre><hr></body></html>";
	
	Response	res;
	res.setStatus(200);
	res.setHeader("Content-Type", "text/html; charset=UTF-8");
	res.setBody(html.str());
	res.build();
	return (res);
}
