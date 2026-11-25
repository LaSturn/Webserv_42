/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Request.hpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: csturny <csturny@student.42lausanne.ch>    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/04/07 14:30:21 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/06/03 21:59:26 by csturny          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef REQUEST_HPP
# define REQUEST_HPP

# include <string>
# include <map>
# include <sstream>
# include <algorithm>

class Request
{
	public:
		enum State
		{
			READING_HEADERS,
			READING_BODY,
			COMPLETE,
			ERROR	
		};

		Request();
		~Request();

		bool										feed(const char* data, size_t len); // modif: std::string -> const char* 
		const std::string							&getMethod() const;
		const std::string							&getPath() const;
		const std::string							&getQuery() const;
		const std::string							&getVersion() const;
		std::string									getHeader(const std::string &key) const;
		const std::map<std::string, std::string>	&getHeaders() const;
		const std::string							&getBody() const;
		size_t										getContentLength() const;
		bool										hasError() const;
		int											getErrorCode() const;
		void 										setMaxBodySize(size_t size);

	private:
		std::string							_buffer;
		State								_state;
		std::string							_method;
		std::string							_path;
		std::string							_query;
		std::string							_version;
		std::map<std::string, std::string>	_headers;
		std::string							_body;
		size_t								_content_length;
		bool								_chunked;
		size_t								_body_start;
		int									_error_code;
		size_t 								_maxBodySize;
		size_t								_chunk_parse_pos;
	
		void	_parseRequestLine(const std::string &line);
		void	_parseHeaders();
		void	_parseChunkedBody();

};

#endif