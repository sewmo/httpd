# httpd

A simple HTTP/1.0 web server in C.

**Created:** 16 May 2026  
**Last changed:** 29 June 2026

> **Status:** Unfinished. The current version does not link, see Known bugs.

## About

Serves static files from a folder over raw sockets, with no web framework or library. It parses the request line, picks a content type, blocks `..` in paths, and answers with 200, 400, 403, 404, 501 or 505.

I later reworked this code into [exportd](https://github.com/sewmo/exportd).

## Tools and libraries

- GCC and GNU Make
- C standard library and POSIX sockets

## Building

```
mkdir -p build
make   # fails for now
```

## Usage

```
$ ./httpd -d web -p 8080 -v
```

| Option | Meaning |
|---|---|
| `-d`, `--directory` | Folder to serve |
| `-p`, `--port` | Port to listen on |
| `-q`, `--queues` | Maximum queued connections |
| `-v`, `--verbose` | Print each request and response |
| `-h`, `--help` | Show help |

This is a learning project. Don't expose it to the internet.

## To do

- Serve several clients at once.
- Read the Host, User-Agent and Accept headers.
- Access and error logs.
- Better content type detection.
- Special characters in paths.

## Known bugs

- `default_config` is declared but never written, so linking fails.
- The length of the request line isn't checked.
- Error responses are missing the blank line that ends the headers.

## License

MIT, see [LICENSE](LICENSE).
