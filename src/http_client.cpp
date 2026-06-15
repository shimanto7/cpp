#include "http_client.h"
#include "logger.h"
#include <curl/curl.h>
#include <sstream>
#include <stdexcept>

HttpClient::HttpClient() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl_ = curl_easy_init();
    if (!curl_)
        throw std::runtime_error("Failed to initialize libcurl");
}

HttpClient::~HttpClient() {
    if (curl_) curl_easy_cleanup(static_cast<CURL*>(curl_));
    curl_global_cleanup();
}

void HttpClient::set_auth_token(const std::string& token) {
    auth_token_ = token;
}

void HttpClient::clear_auth_token() {
    auth_token_.clear();
}

size_t HttpClient::write_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* buf = static_cast<std::string*>(userdata);
    buf->append(ptr, size * nmemb);
    return size * nmemb;
}

std::string HttpClient::build_url(const std::string& base,
                                   const std::map<std::string, std::string>& params) {
    if (params.empty()) return base;
    std::string url = base + "?";
    bool first = true;
    for (auto& [k, v] : params) {
        if (!first) url += "&";
        CURL* c = static_cast<CURL*>(curl_);
        char* ek = curl_easy_escape(c, k.c_str(), 0);
        char* ev = curl_easy_escape(c, v.c_str(), 0);
        url += std::string(ek) + "=" + std::string(ev);
        curl_free(ek);
        curl_free(ev);
        first = false;
    }
    return url;
}

HttpResponse HttpClient::get(const std::string& url,
                              const std::map<std::string, std::string>& params) {
    CURL* c = static_cast<CURL*>(curl_);
    std::string response_body;
    std::string full_url = build_url(url, params);

    curl_easy_reset(c);
    curl_easy_setopt(c, CURLOPT_URL, full_url.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/json");
    if (!auth_token_.empty()) {
        std::string auth = "Authorization: Bearer " + auth_token_;
        headers = curl_slist_append(headers, auth.c_str());
    }
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);

    CURLcode res = curl_easy_perform(c);
    curl_slist_free_all(headers);

    HttpResponse resp;
    if (res != CURLE_OK) {
        LOG_ERROR("HTTP GET failed: " + std::string(curl_easy_strerror(res)));
        resp.status_code = 0;
        return resp;
    }

    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    resp.status_code = static_cast<int>(code);
    resp.body = response_body;

    LOG_DEBUG("GET " + full_url + " -> " + std::to_string(resp.status_code));
    return resp;
}

HttpResponse HttpClient::post(const std::string& url, const std::string& json_body) {
    CURL* c = static_cast<CURL*>(curl_);
    std::string response_body;

    curl_easy_reset(c);
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, json_body.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (!auth_token_.empty()) {
        std::string auth = "Authorization: Bearer " + auth_token_;
        headers = curl_slist_append(headers, auth.c_str());
    }
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);

    CURLcode res = curl_easy_perform(c);
    curl_slist_free_all(headers);

    HttpResponse resp;
    if (res != CURLE_OK) {
        LOG_ERROR("HTTP POST failed: " + std::string(curl_easy_strerror(res)));
        resp.status_code = 0;
        return resp;
    }

    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    resp.status_code = static_cast<int>(code);
    resp.body = response_body;

    LOG_DEBUG("POST " + url + " -> " + std::to_string(resp.status_code));
    return resp;
}

HttpResponse HttpClient::post_form(const std::string& url,
                                    const std::map<std::string, std::string>& fields) {
    CURL* c = static_cast<CURL*>(curl_);
    std::string body;
    bool first = true;
    for (auto& [k, v] : fields) {
        if (!first) body += "&";
        char* ek = curl_easy_escape(c, k.c_str(), 0);
        char* ev = curl_easy_escape(c, v.c_str(), 0);
        body += std::string(ek) + "=" + std::string(ev);
        curl_free(ek);
        curl_free(ev);
        first = false;
    }

    std::string response_body;
    curl_easy_reset(c);
    curl_easy_setopt(c, CURLOPT_URL, url.c_str());
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 30L);

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, headers);

    CURLcode res = curl_easy_perform(c);
    curl_slist_free_all(headers);

    HttpResponse resp;
    if (res != CURLE_OK) {
        resp.status_code = 0;
        return resp;
    }
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    resp.status_code = static_cast<int>(code);
    resp.body = response_body;
    return resp;
}
