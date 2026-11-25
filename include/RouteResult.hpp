/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   RouteResult.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: csturny <csturny@student.42lausanne.ch>    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/04/09 13:29:25 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/06/10 15:28:40 by csturny          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef ROUTERESULT_HPP
# define ROUTERESULT_HPP

# include <string>
# include "Parsing.hpp"

enum RouteAction
{
	ROUTE_STATIC,
	ROUTE_CGI,
	ROUTE_REDIRECT,
	ROUTE_AUTOINDEX,
	ROUTE_UPLOAD,
	ROUTE_DELETE,
	ROUTE_ERROR	
};


class RouteResult
{
	public:
		RouteResult();

		RouteAction	action;
		int			status_code;

		const LocationConfig	*location;
		std::string				uri;
		std::string				filesystem_path;
		std::string				redirect_url;
		std::string				cgi_interpreter_path;
		std::string				cgi_script_path;
		std::string				upload_path;
};

#endif