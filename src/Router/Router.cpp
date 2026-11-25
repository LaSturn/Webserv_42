/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Router.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: lsadikaj <lsadikaj@student.42lausanne.ch>  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/04/09 14:00:42 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/06/28 17:57:28 by lsadikaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Router.hpp"

// Builds a default route result: error action, no status, no location
RouteResult::RouteResult() : action(ROUTE_ERROR), status_code(0), location(NULL)
{
}

// Resolves a request into a concrete action, walking through routing phases
RouteResult Router::resolve(const Request &request,
                             const ServerConfig &server_config) const
{
    RouteResult result;
    std::string uri = request.getPath();

	//  1. find the best-matching location (longest prefix), 404 if none
    std::pair<const LocationConfig*, std::string> loc_result = 
        findBestLocation(uri, server_config);
    const LocationConfig *location = loc_result.first;
    std::string loc_path = loc_result.second;
    if (location == NULL)
    {
        result.action = ROUTE_ERROR;
        result.status_code = 404;
        return (result);
    }
    result.location = location;
    result.uri = uri;

	//  2. apply a configured redirection if present
    if (hasRedirection(*location))
    {
        result.action = ROUTE_REDIRECT;
        result.status_code = location->redirection.first;
        result.redirect_url = location->redirection.second;
        return (result);
    }

	//  3. reject if the method is not allowed (405)
    if (!isMethodAllowed(request.getMethod(), *location))
    {
        result.action = ROUTE_ERROR;
        result.status_code = 405;
        return (result);
    }

	//  4. build the on-disk path, reject traversal attempts (403)
    std::string fs_path = buildFilesystemPath(uri, *location, loc_path);
    if (fs_path.empty())
    {
        result.action = ROUTE_ERROR;
        result.status_code = 403;
        return (result);
    }

    result.filesystem_path = fs_path;

	//  5. dispatch to CGI if the extension matches a configured handler
    size_t dot_pos = fs_path.rfind('.');
    if (dot_pos != std::string::npos)
    {
        std::string ext = fs_path.substr(dot_pos);
        if (location->cgiExtensions.count(ext) > 0)
        {
            result.action = ROUTE_CGI;
            result.status_code = 200;
            result.cgi_script_path = fs_path;
            result.cgi_interpreter_path = location->cgiExtensions.at(ext);
            return (result);
        }
    }

	//  6. handle POST: upload if enabled, otherwise accept as static
    if (request.getMethod() == "POST")
    {
        if (location->upload_enabled && !location->upload_path.empty())
        {
            result.action = ROUTE_UPLOAD;
            result.status_code = 201;
            result.upload_path = location->upload_path;
            return (result);
        }
        result.action = ROUTE_STATIC;
        result.status_code = 200;
        result.filesystem_path = fs_path;
        return (result);
    }

	//  7. if it is a directory: redirect for trailing slash, serve index,
	//     list it (autoindex), or 404
    if (isDirectory(fs_path))
    {
        if (!uri.empty() && uri[uri.size() - 1] != '/')
        {
            result.action       = ROUTE_REDIRECT;
            result.status_code  = 301;
            result.redirect_url = uri + "/";
            return (result);
        }

        std::string index_path = fs_path + "/" + location->default_file;
        if (!location->default_file.empty() && fileExists(index_path))
        {
            result.action          = ROUTE_STATIC;
            result.status_code     = 200;
            result.filesystem_path = index_path;
            return (result);
        }

        if (location->autoindex)
        {
            result.action      = ROUTE_AUTOINDEX;
            result.status_code = 200;
            return (result);
        }

        result.action      = ROUTE_ERROR;
        result.status_code = 404;
        return (result);
    }

	//  8. otherwise serve the file, delete it (DELETE), or 404 if missing
    if (!fileExists(fs_path))
    {
        result.action = ROUTE_ERROR;
        result.status_code = 404;
        return (result);
    }
    if (request.getMethod() == "DELETE")
    {
        result.action = ROUTE_DELETE;
        result.status_code = 200;
        return (result);
    }
    result.action = ROUTE_STATIC;
    result.status_code = 200;
    return (result);
}

// Finds the location whose prefix best matches the URI (longest match wins)
std::pair<const LocationConfig*, std::string> Router::findBestLocation(
                                const std::string &uri,
                                const ServerConfig &server_config) const
{
    const LocationConfig *best = NULL;
    std::string best_path = "";
    size_t best_length = 0;

    std::map<std::string, LocationConfig>::const_iterator it;
    for (it = server_config.locations.begin();
         it != server_config.locations.end(); ++it)
    {
        const std::string    &loc_path = it->first;
        const LocationConfig &loc_config = it->second;

        if (uri.substr(0, loc_path.size()) != loc_path)
            continue ;

        if (uri.size() > loc_path.size()
            && uri[loc_path.size()] != '/'
            && loc_path[loc_path.size() - 1] != '/')
            continue ;

        if (loc_path.size() > best_length)
        {
            best_length = loc_path.size();
            best = &loc_config;
            best_path = loc_path;
        }
    }
    return (std::make_pair(best, best_path));
}

// Returns true if the method is in the location's allowed methods list
bool Router::isMethodAllowed(const std::string &method,
                              const LocationConfig &location) const
{
    std::vector<std::string>::const_iterator it = std::find(
        location.methods.begin(), location.methods.end(), method);
    
    return (it != location.methods.end());
}

// Builds the on-disk path: strips the location prefix, appends the rest to the root
std::string Router::buildFilesystemPath(const std::string &uri,
                                         const LocationConfig &location,
                                         const std::string &loc_path) const
{
    if (location.root.empty())
        return "";

    std::string root = location.root;
    if (root[root.size() - 1] == '/')
        root = root.substr(0, root.size() - 1);

    std::string relative_uri = uri.substr(loc_path.size());
    if (relative_uri.empty() || relative_uri[0] != '/')
        relative_uri = "/" + relative_uri;

    std::string full_path = normalizePath(root + relative_uri);

    if (full_path.substr(0, root.size()) != root)
        return "";

    return (full_path);
}

// Resolves '.' and '..' segments to prevent directory traversal outside the root
std::string Router::normalizePath(const std::string &path) const
{
    std::vector<std::string> segments;
    std::istringstream       iss(path);
    std::string              segment;

    while (std::getline(iss, segment, '/'))
    {
        if (segment.empty() || segment == ".")
            continue;
        if (segment == "..")
        {
            if (!segments.empty())
                segments.pop_back();
        }
        else
            segments.push_back(segment);
    }

    std::string result = "/";
    for (size_t i = 0; i < segments.size(); i++)
    {
        result += segments[i];
        if (i < segments.size() - 1)
            result += "/";
    }
    return (result);
}

// Returns true if the path is an existing directory
bool Router::isDirectory(const std::string &path) const
{
    struct stat info;
    
    if (stat(path.c_str(), &info) != 0)
        return (false);

    return (S_ISDIR(info.st_mode));
}

// Returns true if the path is an existing regular file
bool Router::fileExists(const std::string &path) const
{
    struct stat info;

    if (stat(path.c_str(), &info) != 0)
        return (false);
    
    return (S_ISREG(info.st_mode));
}

// Returns true if the location defines a redirection
bool Router::hasRedirection(const LocationConfig &location) const
{
    return (location.redirection.first != 0);
}
