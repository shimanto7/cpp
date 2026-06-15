#pragma once
#include <string>
#include <map>
#include <stdexcept>

struct HttpResponse {
    int         status_code = 0;
    std::string body;
    bool        ok() const { return status_code >= 200 && status_code < 300; }
};

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    void set_auth_token(const std::string& token);
    void clear_auth_token();

    HttpResponse get(const std::string& url,
                     const std::map<std::string, std::string>& params = {});

    HttpResponse post(const std::string& url, const std::string& json_body);

    HttpResponse post_form(const std::string& url,
                           const std::map<std::string, std::string>& fields);

private:
    void* curl_;  // CURL* handle, opaque to avoid curl.h in header
    std::string auth_token_;

    std::string build_url(const std::string& base,
                          const std::map<std::string, std::string>& params);
    static size_t write_cb(char* ptr, size_t size, size_t nmemb, void* userdata);
};
