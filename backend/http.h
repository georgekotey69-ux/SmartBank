#ifndef HTTP_H
#define HTTP_H

#include <winsock2.h>

/* one request from the browser, cut into pieces */
typedef struct
{
    char method[8];
    char path[256];
    char query[256];
    char body[4096];
    int bodyLength;
    char cookie[1024];
} HttpRequest;

/* opens the door on a port, gives back the socket or INVALID_SOCKET if it failed */
SOCKET http_start(int port);

/* reads one request from a browser, gives 1 if it worked and 0 if not.
   a request that does not say it is for localhost is refused */
int http_read_request(SOCKET client, HttpRequest *req);

/* finds one cookie by name, like sb_session, gives 1 if found and it fits in out */
int http_get_cookie(const HttpRequest *req, const char *name, char *out, int size);

/* sends an answer to the browser */
void http_send(SOCKET client, int status, const char *contentType, const char *body, int length);

/* same, with extra header lines, each one must end with a line break, or NULL for none */
void http_send_ex(SOCKET client, int status, const char *contentType, const char *body, int length, const char *extraHeaders);

/* sends a short plain text answer */
void http_send_text(SOCKET client, int status, const char *text);

/* sends the browser to another page, and can set a cookie at the same time (or NULL) */
void http_redirect(SOCKET client, const char *location, const char *setCookie);

/* sends a file from the frontend folder, only if the path is safe.
   gives 200 if it sent the file. if it gives 404 or 500 it sent nothing, so the caller shows an error page */
int http_send_file(SOCKET client, const char *root, const char *urlPath);

#endif