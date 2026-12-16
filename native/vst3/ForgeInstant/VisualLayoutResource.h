#pragma once
// Optional resource loading happens during factory initialization, never in DSP.
#include "VisualLayout.h"
#include <filesystem>
#include <fstream>
#include <system_error>

namespace forge_visual {
enum class ResourceStatus { absent, loaded, invalid };
inline ResourceStatus readResource(const std::filesystem::path& path,
        const unsigned char* fingerprint,const unsigned char* product,
        const std::uint32_t* ids,std::size_t count,Layout& out) noexcept {
    try {
        std::error_code ec;
        const auto status=std::filesystem::symlink_status(path,ec);
        if(status.type()==std::filesystem::file_type::not_found &&
           (!ec || ec==std::errc::no_such_file_or_directory))return ResourceStatus::absent;
        // Fail closed for unreadable paths, symlinks, directories and special files.
        if(ec||!std::filesystem::is_regular_file(status))return ResourceStatus::invalid;
        std::ifstream in(path,std::ios::binary);
        if(!in)return ResourceStatus::invalid;
        std::array<unsigned char,maxBytes+1> bytes{};
        in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        const auto size=in.gcount();
        if(in.bad()||size<0||static_cast<std::size_t>(size)>maxBytes||!in.eof())return ResourceStatus::invalid;
        Layout candidate{};
        if(!decode(bytes.data(),static_cast<std::size_t>(size),fingerprint,product,ids,count,candidate))return ResourceStatus::invalid;
        out=candidate;return ResourceStatus::loaded;
    } catch(...) {return ResourceStatus::invalid;}
}
}
