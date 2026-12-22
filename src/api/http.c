#include "http.h"
#include "../utils/util.h"

#ifndef HAVE_CURL
int http_get(const char *url, char **body)
{
    (void)url;
    *body = NULL;
    return fail("Esta versión se compiló sin libcurl: cargá las cotizaciones a mano.");
}
#else
#include <curl/curl.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BODY (4u * 1024 * 1024)
typedef struct
{
    char *data;
    size_t n;
} Buffer;

static size_t receive(char *ptr, size_t size, size_t count, void *ctx)
{
    Buffer *b = ctx;
    size_t n = size * count;
    if (n > MAX_BODY - b->n) return 0; /* corta la descarga */
    char *grown = realloc(b->data, b->n + n + 1);
    if (!grown) return 0;
    b->data = grown;
    memcpy(b->data + b->n, ptr, n);
    b->n += n;
    b->data[b->n] = '\0';
    return n;
}

int http_get(const char *url, char **body)
{
    static int ready;
    Buffer b = {0};
    long status = 0;
    *body = NULL;
    if (!ready && curl_global_init(CURL_GLOBAL_DEFAULT)) return fail("No pude iniciar la conexión.");
    ready = 1;
    CURL *c = curl_easy_init();
    if (!c) return fail("No pude iniciar la conexión.");
    /* Si alguna opción de seguridad no se puede fijar, no se descarga nada. */
    CURLcode rc = curl_easy_setopt(c, CURLOPT_URL, url);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_MAXREDIRS, 3L);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 8L);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_TIMEOUT, 20L);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_USERAGENT, "MiCapitalC/1.0");
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_SSL_OPTIONS, (long)CURLSSLOPT_NATIVE_CA); /* certificados de Windows */
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
    if (!rc) rc = curl_easy_setopt(c, CURLOPT_WRITEDATA, &b);
    if (!rc) rc = curl_easy_perform(c);
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_cleanup(c);
    if (rc != CURLE_OK || status != 200 || !b.data)
    {
        free(b.data);
        return rc != CURLE_OK ? fail("Sin conexión: %s", curl_easy_strerror(rc)) : fail("El servidor respondió %ld.", status);
    }
    *body = b.data;
    return 0;
}
#endif
