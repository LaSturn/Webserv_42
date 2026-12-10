# Webserv — HTTP/1.1 Server in C++98

*This project has been created as part of the 42 curriculum by lsadikaj, csturny, jiparcer.*

## Description

Webserv is a custom HTTP/1.1 server written in C++98, built from scratch as part of the 42 curriculum. It handles multiple simultaneous client connections using a non-blocking I/O model based on epoll, supports static file serving, file uploads, directory listing, HTTP redirections, and CGI script execution for dynamic content generation.

The server is configured via a NGINX-inspired configuration file and supports multiple virtual servers on different ports and interfaces simultaneously.

## My Contributions

- Design and implementation of the HTTP response module.
- Development of a non-blocking CGI execution engine.
- Integration of CGI processes into the epoll event loop.
- UNIX process management, pipes and partial I/O.
- Timeout handling, resource management and functional testing.

## Instructions

### Requirements

- Linux OS (epoll is Linux-specific)
- g++ compiler with C++98 support
- Python3 for CGI scripts (optional)
- Siege for stress testing (optional)

### Compilation

```bash
make
```

### Execution

```bash
# With default config
./webserv

# With custom config file
./webserv path/to/config.conf
```

### Configuration file example

```nginx
server {
    listen 127.0.0.1:8080;
    server_name monsite.com;
    client_max_body_size 1000000;
    error_page 404 /erreurs/404.html;
    error_page 500 /erreurs/500.html;

    location / {
        allow_methods GET;
        root /tmp/www/html;
        index index.html;
        autoindex off;
    }

    location /upload {
        allow_methods GET POST DELETE;
        root /tmp/www/data;
        upload_enable on;
        upload_store /tmp/www/data/upload;
    }

    location /scripts {
        allow_methods GET POST;
        root /tmp/www/cgi-bin;
        cgi_ext .py /usr/bin/python3;
    }
}
```

### Supported directives

| Directive | Scope | Description |
|-----------|-------|-------------|
| `listen` | server | IP address and port to listen on |
| `server_name` | server | Virtual host name |
| `client_max_body_size` | server | Maximum request body size in bytes |
| `error_page` | server | Custom error page for a specific HTTP code |
| `location` | server | Route configuration block |
| `allow_methods` | location | Accepted HTTP methods (GET, POST, DELETE) |
| `root` | location | Root directory for file serving |
| `index` | location | Default file to serve for directory requests |
| `autoindex` | location | Enable directory listing (on/off) |
| `upload_enable` | location | Enable file uploads (on/off) |
| `upload_store` | location | Directory where uploaded files are stored |
| `return` | location | HTTP redirection with status code and URL |
| `cgi_ext` | location | CGI extension and interpreter path |

### Testing the server

```bash
# Setup test environment
bash setup_test_eval.sh

# Run automated tests
bash run_tests_eval.sh

# Stress test with Siege
siege -b -c 10 -t 30S http://127.0.0.1:8080/
```

### Supported features

- HTTP/1.1 and HTTP/1.0
- Methods : GET, POST, DELETE
- Static file serving with correct MIME types
- Directory listing (autoindex)
- Custom error pages
- File upload and deletion
- HTTP redirections (301)
- CGI script execution (Python, PHP, ...)
- CGI timeout handling (504)
- Keep-alive connections
- Chunked transfer encoding
- Multiple virtual servers on different ports
- Non-blocking I/O with epoll (single process, single thread)

## Resources

### Documentation

- [RFC 7230 - HTTP/1.1 Message Syntax and Routing](https://tools.ietf.org/html/rfc7230)
- [RFC 7231 - HTTP/1.1 Semantics and Content](https://tools.ietf.org/html/rfc7231)
- [RFC 3875 - The Common Gateway Interface (CGI)](https://tools.ietf.org/html/rfc3875)
- [Linux man pages - epoll](https://man7.org/linux/man-pages/man7/epoll.7.html)
- [Linux man pages - socket](https://man7.org/linux/man-pages/man2/socket.2.html)
- [NGINX documentation](https://nginx.org/en/docs/)
- [The Linux Programming Interface - Michael Kerrisk](https://man7.org/tlpi/)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [MDN Web Docs - HTTP](https://developer.mozilla.org/en-US/docs/Web/HTTP)

### AI usage

Claude (Anthropic) was used throughout this project for the following purposes:

- **Architecture design** : defining the class structure (Request, Router, RouteResult, FileHandler) and their interactions within the epoll event loop
- **Concept explanation** : understanding TCP/IP networking, epoll level-triggered vs edge-triggered modes, HTTP/1.1 protocol details, CGI specification, and Unix system calls (stat, unlink, opendir, etc.)
- **Code review** : identifying bugs such as missing return statements on error paths, incorrect path traversal detection, and errno usage violations
- **Debugging** : analyzing compilation errors, linker errors, and runtime issues during testing
- **Test design** : building the automated test suite and identifying edge cases to cover for the evaluation

All code was written and understood by the team members. AI was used as a learning and debugging assistant, not as a code generator.
