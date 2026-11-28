#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>


namespace dpso::net {


class Response {
public:
    virtual ~Response() = default;

    // Returns size of response data. This is a cached value of the
    // Content-Length header, if any.
    virtual std::optional<std::int64_t> getSize() const = 0;

    // Read up to dstSize bytes from the response. Returns the number
    // of bytes read, which may be less than dstSize if the end of
    // data is reached. Throws net::Error on error.
    virtual std::size_t read(void* dst, std::size_t dstSize) = 0;
};


// Make HTTP GET request.
//
// Throws net::Error on error, or on any HTTP response code other than
// 200.
std::unique_ptr<Response> makeGetRequest(
    std::string_view url, std::string_view userAgent);


}
