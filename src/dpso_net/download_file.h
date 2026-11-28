#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>


namespace dpso::net {


// If the file size is unknown (e.g. the server does not provide
// the Content-Length header), the function is called with nullopt
// totalSize.
//
// During download, the file is read from the server in chunks. The
// progress handler is called for each chunk, with the chunk argument
// pointing to a buffer of chunkSize bytes. chunkSize is always >= 0,
// and is already included in curSize.
//
// Returns false to terminate downloading and remove a partially
// downloaded file.
using DownloadProgressHandler = std::function<
    bool(
        std::int64_t curSize,
        std::optional<std::int64_t> totalSize,
        const std::uint8_t* chunk,
        std::int64_t chunkSize)>;


// The function will not download the file directly to filePath, but
// instead will use a temporary file named as filePath with an extra
// extension. Once the temporary file is downloaded, it's renamed to
// filePath, silently rewriting an existing file, if any.
//
// The function does not create the directory chain for filePath.
//
// Throws net::Error.
void downloadFile(
    std::string_view url,
    std::string_view userAgent,
    std::string_view filePath,
    const DownloadProgressHandler& progressHandler);


}
