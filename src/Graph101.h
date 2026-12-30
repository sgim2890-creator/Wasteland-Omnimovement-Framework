#pragma once
#include <filesystem>
namespace wof::graph101 {
const wchar_t* prepare(const std::filesystem::path& data,unsigned& built) noexcept;
bool start(unsigned&) noexcept;
}
