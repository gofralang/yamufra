#include <curl/curl.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef __APPLE__
    #include <CommonCrypto/CommonDigest.h>
#else
    #error "api_shim: no MD5 implementation for this platform (OpenSSL/CommonCrypto required)"
#endif

#define YA_YAM_SALT "XGRlBW9FXlekgbPrRHuSiA"

#define YA_CLIENT_HEADER "X-Yandex-Music-Client: YandexMusicAndroid/24023621"
#define YA_LANG_HEADER   "Accept-Language: ru"

struct ya_sink
{
    char *buf;
    int cap;
    int written;
    int truncated;
};

static size_t ya_sink_cb(void *ptr, size_t size, size_t nmemb, void *user)
{
    struct ya_sink *s = (struct ya_sink *)user;
    size_t want = size * nmemb;
    int room = s->cap - 1 - s->written;

    if (room <= 0)
    {
        s->truncated = 1;
        return 0;
    }

    size_t take = (want < (size_t)room) ? want : (size_t)room;
    memcpy(s->buf + s->written, ptr, take);
    s->written += (int)take;

    if (take < want)
    {
        s->truncated = 1;
        return 0;
    }
    return nmemb;
}

static int ya_curl_ready = 0;

static void ya_ensure_curl(void)
{
    if (!ya_curl_ready)
    {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        ya_curl_ready = 1;
    }
}

static long long ya_perform(const char *url, const char *token, const char *post_body,
                      char *out, int cap, int *status_out)
{
    if (url == NULL || out == NULL || cap <= 1)
        return -1;

    ya_ensure_curl();
    out[0] = '\0';

    struct ya_sink sink = {.buf = out, .cap = cap, .written = 0, .truncated = 0};

    CURL *h = curl_easy_init();
    if (h == NULL)
        return -1;

    struct curl_slist *headers = NULL;
    if (token != NULL && token[0] != '\0') {
        char auth[640];
        snprintf(auth, sizeof(auth), "Authorization: OAuth %s", token);
        headers = curl_slist_append(headers, auth);
    }
    headers = curl_slist_append(headers, YA_CLIENT_HEADER);
    headers = curl_slist_append(headers, YA_LANG_HEADER);

    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, ya_sink_cb);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 6000L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, 25000L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);

    if (post_body != NULL)
    {
        curl_easy_setopt(h, CURLOPT_POST, 1L);
        curl_easy_setopt(h, CURLOPT_POSTFIELDS, post_body);
    }

    CURLcode rc = curl_easy_perform(h);

    long code = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    if (status_out != NULL)
        *status_out = (int)code;

    int written = sink.written;
    out[written] = '\0';

    curl_slist_free_all(headers);
    curl_easy_cleanup(h);

    if (rc != CURLE_OK && !sink.truncated)
        return -(int)rc;

    return written;
}

// GET with optional OAuth header; body bytes NUL-terminated into out, HTTP code via status_out; size or negative curl code.
long long ya_http_get(const char *url, const char *oauth_token, char *out, int cap, int *status_out)
{
    return ya_perform(url, oauth_token, NULL, out, cap, status_out);
}

// POST form-urlencoded with optional OAuth header; same return contract as ya_http_get.
long long ya_http_post_form(const char *url, const char *oauth_token, const char *form_body,
                     char *out, int cap, int *status_out)
{
    return ya_perform(url, oauth_token, form_body, out, cap, status_out);
}

// Download url to out_path via .part + rename; byte count or negative curl code.
long long ya_http_download_to_file(const char *url, const char *out_path)
{
    if (url == NULL || out_path == NULL) return -1;
    ya_ensure_curl();

    char part_path[512];
    snprintf(part_path, sizeof(part_path), "%s.part", out_path);

    FILE *f = fopen(part_path, "wb");
    if (f == NULL) return -2;

    CURL *h = curl_easy_init();
    if (h == NULL) { fclose(f); remove(part_path); return -1; }

    struct curl_slist *headers = NULL;
    headers = curl_slist_append(headers, YA_CLIENT_HEADER);

    curl_easy_setopt(h, CURLOPT_URL, url);
    curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, fwrite);
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 8000L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, 60000L);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);

    CURLcode rc = curl_easy_perform(h);

    long code = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(h);
    fclose(f);

    if (rc != CURLE_OK) { remove(part_path); return -(int)rc; }
    if (code >= 400)   { remove(part_path); return -(int)code; }

    if (rename(part_path, out_path) != 0) { remove(part_path); return -3; }
    struct stat st;
    if (stat(out_path, &st) != 0) return -4;
    return (int)st.st_size;
}

// Build the signed get-mp3 URL: md5(salt + path[1:] + s); link length or negative code.
long long ya_yam_build_legacy_link(const char *host, const char *path, const char *ts,
                             const char *s, char *out, int cap)
{
    if (host == NULL || path == NULL || ts == NULL || s == NULL || out == NULL || cap <= 1)
        return -1;

    const char *path_body = path[0] == '/' ? path + 1 : path;

    char seed[2300];
    int n = snprintf(seed, sizeof(seed), YA_YAM_SALT "%s%s", path_body, s);
    if (n <= 0 || (size_t)n >= sizeof(seed)) return -2;

    unsigned char digest[CC_MD5_DIGEST_LENGTH];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    CC_MD5((const unsigned char *)seed, (CC_LONG)n, digest);
#pragma clang diagnostic pop

    char sign_hex[33];
    for (int i = 0; i < CC_MD5_DIGEST_LENGTH; i++)
        snprintf(sign_hex + i * 2, 3, "%02x", digest[i]);

    int written = snprintf(out, (size_t)cap, "https://%s/get-mp3/%s/%s%s", host, sign_hex, ts, path);
    if (written <= 0 || (size_t)written >= (size_t)cap) return -3;
    return written;
}
