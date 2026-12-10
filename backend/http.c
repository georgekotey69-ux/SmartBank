#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "http.h"

/* send() can send only part of the bytes, so we keep going until all are sent */
static void send_all(SOCKET s, const char *data, int length)
{
    int sent = 0;
    int n;

    while (sent < length)
    {
        n = send(s, data + sent, length - sent, 0);

        if (n <= 0)
            return;

        sent += n;
    }
}

/* the words that go with each status number */
static const char *status_text(int status)
{
    if (status == 200) return "OK";
    if (status == 303) return "See Other";
    if (status == 400) return "Bad Request";
    if (status == 401) return "Unauthorized";
    if (status == 403) return "Forbidden";
    if (status == 404) return "Not Found";
    if (status == 405) return "Method Not Allowed";
    if (status == 409) return "Conflict";
    if (status == 429) return "Too Many Requests";
    if (status == 503) return "Service Unavailable";
    return "Internal Server Error";
}

/* tells the browser what kind of file this is, gives NULL for kinds we don't allow */
static const char *content_type(const char *path)
{
    const char *dot = strrchr(path, '.');

    if (dot == NULL)
        return NULL;

    if (_stricmp(dot, ".html") == 0) return "text/html; charset=utf-8";
    if (_stricmp(dot, ".css") == 0) return "text/css; charset=utf-8";
    if (_stricmp(dot, ".js") == 0) return "text/javascript; charset=utf-8";
    if (_stricmp(dot, ".png") == 0) return "image/png";
    if (_stricmp(dot, ".jpg") == 0) return "image/jpeg";
    if (_stricmp(dot, ".jpeg") == 0) return "image/jpeg";
    if (_stricmp(dot, ".gif") == 0) return "image/gif";
    if (_stricmp(dot, ".svg") == 0) return "image/svg+xml";
    if (_stricmp(dot, ".webp") == 0) return "image/webp";
    if (_stricmp(dot, ".ico") == 0) return "image/x-icon";

    return NULL;
}

/* only letters, numbers and . _ - / are allowed, and never two dots in a row */
static int safe_path(const char *path)
{
    int i;

    if (path[0] != '/' || strlen(path) > 200 || strstr(path, "..") != NULL)
        return 0;

    /* windows treats /./ and // like a single /, so a page could hide behind them */
    if (strstr(path, "//") != NULL || strstr(path, "/.") != NULL)
        return 0;

    for (i = 0; path[i] != '\0'; i++)
    {
        char c = path[i];

        if (!isalnum((unsigned char)c) && c != '/' && c != '.' && c != '_' && c != '-')
            return 0;
    }

    return 1;
}

/* prints one line in the terminal, strange letters become a ? so they can't mess up the screen */
static void log_line(int status, const char *path)
{
    char clean[81];
    int i;

    for (i = 0; i < 80 && path[i] != '\0'; i++)
        clean[i] = (path[i] >= 32 && path[i] <= 126) ? path[i] : '?';

    clean[i] = '\0';
    printf("%d %s\n", status, clean);
}

/* finds one header, like Content-Length, in the top part of the request, gives 1 if found */
static int get_header(const char *headers, const char *name, char *out, int size)
{
    size_t nameLength = strlen(name);
    const char *line = strstr(headers, "\r\n");

    while (line != NULL)
    {
        /* move past the line break */
        line += 2;

        /* an empty line means the top part is over */
        if (line[0] == '\r')
            break;

        if (_strnicmp(line, name, nameLength) == 0 && line[nameLength] == ':')
        {
            const char *value = line + nameLength + 1;
            const char *end = strstr(value, "\r\n");
            int length;

            while (*value == ' ')
                value++;

            if (end == NULL)
                return 0;

            length = (int)(end - value);

            if (length >= size)
                return 0;

            memcpy(out, value, (size_t)length);
            out[length] = '\0';
            return 1;
        }

        line = strstr(line, "\r\n");
    }

    return 0;
}

/* the request must be meant for this computer, a page on another website can trick a browser
   into sending requests to localhost with a different name, and we refuse those */
static int host_ok(const char *host)
{
    return _strnicmp(host, "localhost:", 10) == 0 || _strnicmp(host, "127.0.0.1:", 10) == 0;
}

SOCKET http_start(int port)
{
    WSADATA wsa;
    SOCKET s;
    struct sockaddr_in addr;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return INVALID_SOCKET;

    s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (s == INVALID_SOCKET)
        return INVALID_SOCKET;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    /* only this computer can reach the server, nobody else on the network */
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons((unsigned short)port);

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR ||
        listen(s, 10) == SOCKET_ERROR)
    {
        closesocket(s);
        return INVALID_SOCKET;
    }

    return s;
}

int http_read_request(SOCKET client, HttpRequest *req)
{
    char buffer[8192];
    char target[512];
    char lengthText[32];
    char host[100];
    char *question;
    char *headerEnd;
    char *endNumber;
    long wanted;
    int total = 0;
    int got;
    int have;
    DWORD timeout = 5000;

    req->body[0] = '\0';
    req->bodyLength = 0;
    req->cookie[0] = '\0';

    /* if the visitor goes quiet for 5 seconds, we give up on them */
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));

    /* read until we have the whole top part of the request, it ends with an empty line */
    while (total < (int)sizeof(buffer) - 1)
    {
        got = recv(client, buffer + total, (int)sizeof(buffer) - 1 - total, 0);

        if (got <= 0)
            return 0;

        total += got;
        buffer[total] = '\0';

        if (strstr(buffer, "\r\n\r\n") != NULL)
            break;
    }

    headerEnd = strstr(buffer, "\r\n\r\n");

    if (headerEnd == NULL)
        return 0;

    /* the request must say it is for localhost */
    if (!get_header(buffer, "Host", host, sizeof(host)) || !host_ok(host))
        return 0;

    /* the first line looks like: GET /login.html HTTP/1.1 */
    if (sscanf(buffer, "%7s %511s", req->method, target) != 2)
        return 0;

    /* split the address into the path and the part after the ? */
    question = strchr(target, '?');

    if (question != NULL)
    {
        *question = '\0';

        if (strlen(question + 1) >= sizeof(req->query))
            return 0;

        strcpy(req->query, question + 1);
    }
    else
    {
        req->query[0] = '\0';
    }

    if (strlen(target) >= sizeof(req->path))
        return 0;

    strcpy(req->path, target);

    /* the browser's cookies come in one header, if it is too long we act like there are none */
    get_header(buffer, "Cookie", req->cookie, sizeof(req->cookie));

    /* a POST brings a body, the Content-Length header says how big it is */
    if (strcmp(req->method, "POST") == 0)
    {
        if (!get_header(buffer, "Content-Length", lengthText, sizeof(lengthText)))
            return 0;

        wanted = strtol(lengthText, &endNumber, 10);

        /* it must be a clean number and fit in our body box */
        if (*endNumber != '\0' || wanted < 0 || wanted >= (long)sizeof(req->body))
            return 0;

        /* part of the body may already have arrived with the top part */
        have = total - (int)(headerEnd + 4 - buffer);

        if (have > wanted)
            have = (int)wanted;

        memcpy(req->body, headerEnd + 4, (size_t)have);

        /* wait for the rest of it */
        while (have < wanted)
        {
            got = recv(client, req->body + have, (int)wanted - have, 0);

            if (got <= 0)
                return 0;

            have += got;
        }

        req->body[wanted] = '\0';
        req->bodyLength = (int)wanted;
    }

    return 1;
}

int http_get_cookie(const HttpRequest *req, const char *name, char *out, int size)
{
    size_t nameLength = strlen(name);
    const char *p = req->cookie;

    out[0] = '\0';

    /* cookies look like: one=1; two=2; three=3, look at each one */
    while (*p != '\0')
    {
        const char *end;
        int length;

        while (*p == ' ')
            p++;

        end = strchr(p, ';');

        if (end == NULL)
            end = p + strlen(p);

        /* the name must match exactly and be followed by an = */
        if ((size_t)(end - p) > nameLength && strncmp(p, name, nameLength) == 0 && p[nameLength] == '=')
        {
            length = (int)(end - (p + nameLength + 1));

            if (length >= size)
                return 0;

            memcpy(out, p + nameLength + 1, (size_t)length);
            out[length] = '\0';
            return 1;
        }

        if (*end == '\0')
            break;

        p = end + 1;
    }

    return 0;
}

void http_send_ex(SOCKET client, int status, const char *contentType, const char *body, int length, const char *extraHeaders)
{
    char header[2048];
    int n;

    /* the safety headers tell the browser what it may and may not do with our pages:
       no guessing file types, no hiding our pages inside other pages, no sending our addresses to other sites,
       no camera or microphone, and only loading things from our own site (plus google fonts) */
    n = snprintf(header, sizeof(header),
                 "HTTP/1.1 %d %s\r\n"
                 "Content-Type: %s\r\n"
                 "Content-Length: %d\r\n"
                 "X-Content-Type-Options: nosniff\r\n"
                 "X-Frame-Options: DENY\r\n"
                 "Referrer-Policy: no-referrer\r\n"
                 "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\n"
                 "Content-Security-Policy: default-src 'self'; "
                 "script-src 'self' 'unsafe-inline'; "
                 "style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; "
                 "font-src 'self' https://fonts.gstatic.com data:; "
                 "img-src 'self' data:; connect-src 'self'; object-src 'none'; "
                 "base-uri 'self'; form-action 'self'; frame-ancestors 'none'\r\n"
                 "Cache-Control: no-store\r\n"
                 "Connection: close\r\n"
                 "%s"
                 "\r\n",
                 status, status_text(status), contentType, length,
                 extraHeaders != NULL ? extraHeaders : "");

    if (n < 0 || n >= (int)sizeof(header))
        return;

    send_all(client, header, n);

    if (length > 0)
        send_all(client, body, length);
}

void http_send(SOCKET client, int status, const char *contentType, const char *body, int length)
{
    http_send_ex(client, status, contentType, body, length, NULL);
}

void http_send_text(SOCKET client, int status, const char *text)
{
    http_send(client, status, "text/plain; charset=utf-8", text, (int)strlen(text));
}

void http_redirect(SOCKET client, const char *location, const char *setCookie)
{
    char extra[512];

    if (setCookie != NULL)
        snprintf(extra, sizeof(extra), "Location: %s\r\nSet-Cookie: %s\r\n", location, setCookie);
    else
        snprintf(extra, sizeof(extra), "Location: %s\r\n", location);

    http_send_ex(client, 303, "text/plain; charset=utf-8", "Redirecting", 11, extra);
}

int http_send_file(SOCKET client, const char *root, const char *urlPath)
{
    char fullPath[600];
    const char *type;
    FILE *file;
    long size;
    size_t got;
    char *data;

    /* no path means the home page */
    if (strcmp(urlPath, "/") == 0)
        urlPath = "/index.html";

    /* a bad path or a file kind we don't allow gets the same answer as a missing file */
    type = content_type(urlPath);

    if (!safe_path(urlPath) || type == NULL)
    {
        log_line(404, urlPath);
        return 404;
    }

    snprintf(fullPath, sizeof(fullPath), "%s%s", root, urlPath);
    file = fopen(fullPath, "rb");

    if (file == NULL)
    {
        log_line(404, urlPath);
        return 404;
    }

    /* find out how big the file is */
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);

    /* nothing bigger than 5 million bytes */
    if (size < 0 || size > 5000000)
    {
        fclose(file);
        log_line(500, urlPath);
        return 500;
    }

    data = malloc((size_t)size + 1);

    if (data == NULL)
    {
        fclose(file);
        return 500;
    }

    got = fread(data, 1, (size_t)size, file);
    fclose(file);

    log_line(200, urlPath);
    http_send(client, 200, type, data, (int)got);
    free(data);
    return 200;
}