// SPDX-License-Identifier: MIT OR Apache-2.0
#pragma once

#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace seven_zip {
namespace fs = std::filesystem;

enum class Format { zip, seven };
constexpr uint32_t new_item = UINT32_MAX;

struct Item {
    std::string name;
    uint64_t size = 0;
    bool directory = false;
    bool encrypted = false;
    bool special = false;
    uint32_t block = new_item;
};

struct UpdateItem {
    Item entry;
    uint32_t original = new_item;
    fs::path source;
    std::optional<std::string> memory = std::nullopt;
};

class Archive {
public:
    Archive(Format format, const fs::path& source, const std::string& password, unsigned threads);
    ~Archive();
    Archive(const Archive&) = delete;
    Archive& operator=(const Archive&) = delete;

    std::vector<Item> items() const;
    bool encrypted_headers() const;
    void extract(const std::vector<uint32_t>& indices, const std::vector<fs::path>* paths) const;
    std::string read(uint32_t index, uint64_t limit) const;
    void stream(uint32_t index, std::FILE* destination) const;
    void update(const fs::path& output, const std::vector<UpdateItem>& items,
                bool encrypt, unsigned level, unsigned threads) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

void create(Format format, const fs::path& output, const std::vector<UpdateItem>& items,
            const std::string& password, bool encrypt_headers, unsigned level, unsigned threads);
}
