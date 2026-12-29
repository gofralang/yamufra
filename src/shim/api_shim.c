#include <curl/curl.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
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

static int ya_find_bytes(const char *hay, int hay_len, const char *needle, int needle_len)
{
    if (hay == NULL || needle == NULL || needle_len <= 0 || hay_len < needle_len)
        return -1;
    for (int i = 0; i + needle_len <= hay_len; i++) {
        if (hay[i] != needle[0]) continue;
        if (memcmp(hay + i, needle, (size_t)needle_len) == 0)
            return i;
    }
    return -1;
}

// Extract <tag>value</tag> from exactly xml_len bytes; value length, or -1 (not found) / -2 (does not fit).
long long ya_xml_field(const char *xml, int xml_len, const char *tag, char *out, int cap)
{
    if (xml == NULL || tag == NULL || out == NULL || cap <= 1 || xml_len <= 0)
        return -1;

    size_t tl = strlen(tag);
    if (tl == 0 || tl > 24)
        return -1;

    char open_pat[32];
    char close_pat[32];
    open_pat[0] = '<';
    memcpy(open_pat + 1, tag, tl);
    open_pat[1 + tl] = '>';
    open_pat[2 + tl] = '\0';

    close_pat[0] = '<';
    close_pat[1] = '/';
    memcpy(close_pat + 2, tag, tl);
    close_pat[2 + tl] = '>';
    close_pat[3 + tl] = '\0';

    int os = ya_find_bytes(xml, xml_len, open_pat, (int)(tl + 2));
    if (os < 0)
        return -1;

    int vstart = os + (int)(tl + 2);
    int ce = ya_find_bytes(xml + vstart, xml_len - vstart, close_pat, (int)(tl + 3));
    if (ce < 0)
        return -1;

    int vlen = ce;
    if (vlen > cap - 1)
        return -2;

    memcpy(out, xml + vstart, (size_t)vlen);
    out[vlen] = '\0';
    return vlen;
}

// File existence test.
bool ya_file_exists(const char *path)
{
    if (path == NULL) return false;
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return st.st_size > 0;
}

static bool ya_ensure_dir(const char *dir)
{
    if (mkdir(dir, 0755) == 0) return true;
    struct stat st;
    return (stat(dir, &st) == 0) && S_ISDIR(st.st_mode);
}

// Build the yamufra-cache/<sanitized id>[.preview].mp3 path, creating the directory; false if it does not fit.
bool ya_cache_path_for_track(const char *track_id, int preview, char *out, int cap)
{
    if (track_id == NULL || out == NULL || cap <= 1) return false;
    if (!ya_ensure_dir("yamufra-cache")) return false;

    int n = snprintf(out, (size_t)cap, "yamufra-cache/");
    if (n <= 0 || (size_t)n >= (size_t)cap) return false;

    for (const char *c = track_id; *c != '\0'; c++) {
        if ((size_t)n + 16 > (size_t)cap) return false;
        char ch = *c;
        bool safe = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                    (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_';
        out[n++] = safe ? ch : '_';
    }
    if (preview) {
        memcpy(out + n, ".preview", 9);
        n += 8;
    }
    memcpy(out + n, ".mp3", 5);
    return true;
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

// Byte length of a NUL-terminated string.
long long ya_cstr_len(const char *s)
{
    if (s == NULL) return 0;
    const char *q = s;
    while (*q != '\0') q++;
    return (int)(q - s);
}
