/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Request.cpp                                        :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: lsadikaj <lsadikaj@student.42lausanne.ch>  +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/04/07 14:49:50 by lsadikaj          #+#    #+#             */
/*   Updated: 2026/06/28 17:50:14 by lsadikaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Request.hpp"

// Builds an empty request, ready to read headers. All parsing state starts at zero.
Request::Request() : _state(READING_HEADERS), _content_length(0),
					_chunked(false), _body_start(0), _error_code(0),
					_maxBodySize(0), _chunk_parse_pos(0)
{
}

Request::~Request()
{
}

// Feeds a chunk of received bytes into the parser. Called once per recv().
// Accumulates data, parses headers when complete, then reads the body.
// Returns true when the whole request is parsed (COMPLETE) or invalid (ERROR),
// false when more data is still needed.
bool	Request::feed(const char* data, size_t len)
{
	_buffer.append(data, len);

	if (_state == READING_HEADERS)
	{
		size_t	header_end = _buffer.find("\r\n\r\n");
		if (header_end == std::string::npos)
			return (false);

		_parseRequestLine(_buffer.substr(0, _buffer.find("\r\n")));

		if (_state == ERROR)
			return (true);

		_parseHeaders();

		if (_state == ERROR)
    		return (true);

		_body_start = header_end + 4;
		_state = READING_BODY;
	}
	
	if (_state == READING_BODY)
	{
		size_t	body_received = _buffer.size() - _body_start;

		if (_maxBodySize > 0 && body_received > _maxBodySize)
		{
			_error_code = 413;
			_state = ERROR;
			return (true);
        }

		if (_chunked)
			_parseChunkedBody();
		else if (_content_length == 0)
			_state = COMPLETE;
		else if (body_received >= _content_length)
		{
			_body = _buffer.substr(_body_start, _content_length);
			_state = COMPLETE;
		}
	}
	return (_state == COMPLETE || _state == ERROR);
}

// Returns the HTTP method
const std::string	&Request::getMethod() const
{
	return (_method);
}

// Returns the request path (without query string)
const std::string	&Request::getPath() const
{
	return (_path);
}

// Returns the query string (after '?')
const std::string	&Request::getQuery() const
{
	return (_query);
}

// Returns the HTTP version
const std::string	&Request::getVersion() const
{
	return (_version);
}

// Returns a header value by case-insensitive key, or "" if absent
std::string	Request::getHeader(const std::string &key) const
{
	std::string	lower_key = key;

	std::transform(lower_key.begin(), lower_key.end(), lower_key.begin(), ::tolower);

	std::map<std::string, std::string>::const_iterator	it = _headers.find(lower_key);
	if (it != _headers.end())
		return (it->second);
	
	return ("");
}

// Returns the full map of parsed headers
const std::map<std::string, std::string>	&Request::getHeaders() const
{
	return (_headers);
}

// Returns the parsed body
const std::string	&Request::getBody() const
{
	return (_body);
}

// Returns the declared Content-Length
size_t	Request::getContentLength() const
{
	return (_content_length);
}

// Returns true if parsing failed
bool	Request::hasError() const
{
	return (_state == ERROR);
}

// Returns the HTTP error code set during parsing
int	Request::getErrorCode() const
{
	return (_error_code);
}

// Sets the maximum allowed body size
void Request::setMaxBodySize(size_t size)
{
    _maxBodySize = size;
}

// Parses the request line: extracts and validates method, URI, and HTTP version
void	Request::_parseRequestLine(const std::string &line)
{
	// GET /path HTTP/1.1
	size_t	first_space = line.find(' ');
	if (first_space == std::string::npos)
	{
		_state = ERROR;
		_error_code = 400;
		return ;
	}
	
	size_t	second_space = line.find(' ', first_space + 1);
	if (second_space == std::string::npos)
	{
		_state = ERROR;
		_error_code = 400;
		return ;
	}

	_method = line.substr(0, first_space);
	std::string	full_uri = line.substr(first_space + 1, second_space - first_space - 1);
	_version = line.substr(second_space + 1);

	if (full_uri.size() > 8192)
	{
		_state = ERROR;
		_error_code = 414;
		return ;
	}

	if (_method != "GET" && _method != "POST" && _method != "DELETE")
	{
		_state = ERROR;
		_error_code = 405;
		return ;
	}

	if (_version != "HTTP/1.1" && _version != "HTTP/1.0")
	{
		_state = ERROR;
		_error_code = 400;
		return ;
	}

	size_t	question_mark = full_uri.find('?');
	if (question_mark == std::string::npos)
	{
		_path = full_uri;
		_query = "";
	}
	else
	{
		_path = full_uri.substr(0, question_mark);
		_query = full_uri.substr(question_mark + 1);
	}
}

// Parses header lines into the map; validates Host and Content-Length
void	Request::_parseHeaders()
{

	size_t	start = _buffer.find("\r\n") + 2;
	size_t	end = _buffer.find("\r\n\r\n");

	std::string	header_block = _buffer.substr(start, end - start);

	size_t	pos = 0;
	while (pos < header_block.size())
	{
		size_t	line_end = header_block.find("\r\n", pos);
		if (line_end == std::string::npos)
			line_end = header_block.size();
		
		std::string	line = header_block.substr(pos, line_end - pos);
		pos = line_end + 2;

		if (line.empty())
			continue ;

		size_t	colon = line.find(':');
		if (colon == std::string::npos)
			continue ;

		std::string	key = line.substr(0, colon);
		std::string value = line.substr(colon + 1);

		size_t value_start = value.find_first_not_of(" \t");
		if (value_start != std::string::npos)
			value = value.substr(value_start);
		else
			value = "";

		size_t value_end = value.find_last_not_of(" \t\r");
		if (value_end != std::string::npos)
			value = value.substr(0, value_end + 1);

		std::transform(key.begin(), key.end(), key.begin(), ::tolower);

		_headers[key] = value;
	}

	if (_version == "HTTP/1.1" && 
		(_headers.count("host") == 0 || _headers["host"].empty()))
	{
		_state = ERROR;
		_error_code = 400;
		return ;
	}
	
	if (_headers.count("content-length"))
	{
		std::istringstream	ss(_headers["content-length"]);
		ss >> _content_length;
	}

	if (_headers.count("transfer-encoding"))
	{
		std::string	te = _headers["transfer-encoding"];
		if (te.find("chunked") != std::string::npos)
			_chunked = true;
	}
	
}

// Incrementally decodes a chunked body, resuming from the last parsed position
void Request::_parseChunkedBody()
{
    if (_chunk_parse_pos == 0)
        _chunk_parse_pos = _body_start;

    while (_chunk_parse_pos < _buffer.size())
    {
        size_t line_end = _buffer.find("\r\n", _chunk_parse_pos);
        if (line_end == std::string::npos)
            return ; // incomplet chunk size, wait for more data

        std::string size_str = _buffer.substr(_chunk_parse_pos, line_end - _chunk_parse_pos);
        size_t chunk_size;
        std::istringstream ss(size_str);
        ss >> std::hex >> chunk_size;

        if (chunk_size == 0)
        {
            _state = COMPLETE;
            return;
        }

        size_t data_start = line_end + 2;
        if (data_start + chunk_size + 2 > _buffer.size())
            return ; // incomplet chunk, wait for more data

        _body += _buffer.substr(data_start, chunk_size);
        _chunk_parse_pos = data_start + chunk_size + 2;
    }
}
