// SPDX-License-Identifier: MIT OR Apache-2.0
#include "archive_7z.h"

#include <algorithm>
#include <codecvt>
#include <cstring>
#include <fstream>
#include <locale>
#include <stdexcept>
#include <utility>

#include "CPP/Common/MyWindows.h"
#include "CPP/Common/MyInitGuid.h"
#include "CPP/Common/MyCom.h"
#include "CPP/7zip/Archive/IArchive.h"
#include "CPP/7zip/IPassword.h"
#ifndef _WIN32
#include <dlfcn.h>
#endif

namespace seven_zip {
namespace {
constexpr uint64_t size_limit = 64ULL << 30;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

int library_anchor;

class Library {
public:
    Library() {
#ifdef _WIN32
        HMODULE host = nullptr;
        wchar_t path[32768];
        check(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(&library_anchor), &host),
              "Cannot locate the TigrZip backend");
        auto n = GetModuleFileNameW(host, path, static_cast<DWORD>(std::size(path)));
        check(n && n < std::size(path), "Cannot resolve the TigrZip backend path");
        auto library = fs::path(path, path + n).parent_path() / L"7z.dll";
        handle_ = LoadLibraryExW(library.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        check(handle_ != nullptr, "Missing companion 7z.dll");
#else
        Dl_info info{};
        check(dladdr(&library_anchor, &info) != 0, "Cannot locate the TigrZip backend");
        auto library = fs::absolute(info.dli_fname).parent_path() / "7z.so";
        handle_ = dlopen(library.c_str(), RTLD_LOCAL | RTLD_NOW);
        check(handle_ != nullptr, "Missing or unloadable companion 7z.so");
#endif
    }
    ~Library() {
#ifdef _WIN32
        FreeLibrary(handle_);
#else
        dlclose(handle_);
#endif
    }
    template<class Function>
    Function symbol(const char* name) const {
#ifdef _WIN32
        auto fn = GetProcAddress(handle_, name);
#else
        auto fn = dlsym(handle_, name);
#endif
        check(fn != nullptr, "Incompatible 7-Zip archive library");
        return reinterpret_cast<Function>(fn);
    }
private:
#ifdef _WIN32
    HMODULE handle_ = nullptr;
#else
    void* handle_ = nullptr;
#endif
};

const Library& library() {
    static const Library value;
    return value;
}

template<class Interface>
void handler(Format format, const GUID& iid, CMyComPtr<Interface>& object) {
    const GUID type{0x23170F69, 0x40C1, 0x278A,
                    {0x10, 0, 0, 1, 0x10, static_cast<unsigned char>(format == Format::zip ? 1 : 7), 0, 0}};
    static const auto create = library().symbol<Func_CreateObject>("CreateObject");
    check(create(&type, &iid, reinterpret_cast<void**>(&object)) == S_OK && object,
          "7-Zip cannot load this format");
}

std::wstring wide(const std::string& text) {
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.from_bytes(text);
}

std::string utf8(BSTR text) {
    if (!text) return {};
#ifdef _WIN32
    const auto len = SysStringLen(text);
#else
    static const auto length = library().symbol<decltype(&SysStringLen)>("SysStringLen");
    const auto len = length(text);
#endif
    return std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.to_bytes(text, text + len);
}

HRESULT as_bstr(const std::wstring& text, BSTR* output) {
#ifndef _WIN32
    static const auto SysAllocStringLen = library().symbol<decltype(&::SysAllocStringLen)>("SysAllocStringLen");
#endif
    *output = SysAllocStringLen(text.data(), static_cast<UINT>(text.size()));
    return *output ? S_OK : E_OUTOFMEMORY;
}

struct Property : PROPVARIANT {
    Property(): PROPVARIANT{} {}
    ~Property() {
#ifdef _WIN32
        PropVariantClear(this);
#else
        static const auto clear = library().symbol<decltype(&VariantClear)>("VariantClear");
        clear(this);
#endif
    }
};

uint64_t number(const PROPVARIANT& prop, uint64_t missing = 0) {
    if (prop.vt == VT_UI8) return prop.uhVal.QuadPart;
    if (prop.vt == VT_UI4) return prop.ulVal;
    if (prop.vt == VT_UI2) return prop.uiVal;
    return missing;
}

bool flag(const PROPVARIANT& prop) { return prop.vt == VT_BOOL && prop.boolVal != VARIANT_FALSE; }

template<class ArchiveType>
CMyComPtr<ISetProperties> settings(ArchiveType* archive) {
    CMyComPtr<ISetProperties> props;
    check(archive->QueryInterface(IID_ISetProperties, reinterpret_cast<void**>(&props)) == S_OK && props,
          "7-Zip archive settings are unavailable");
    return props;
}

class InputFile final : public IInStream, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_1(IInStream)
    Z7_IFACE_COM7_IMP(ISequentialInStream)
public:
    explicit InputFile(const fs::path& path) : file_(path, std::ios::binary) {}
private:
    std::ifstream file_;
};

Z7_COM7F_IMF(InputFile::Read(void* data, UInt32 size, UInt32* done)) {
    file_.read(static_cast<char*>(data), size);
    if (done) *done = static_cast<UInt32>(file_.gcount());
    return file_.bad() || (file_.fail() && !file_.eof()) ? E_FAIL : S_OK;
}

Z7_COM7F_IMF(InputFile::Seek(Int64 offset, UInt32 origin, UInt64* pos)) {
    if (origin > 2 || file_.bad()) return E_FAIL;
    file_.clear();
    constexpr std::ios::seekdir dirs[] = {std::ios::beg, std::ios::cur, std::ios::end};
    file_.seekg(offset, dirs[origin]);
    auto next = file_.tellg();
    if (!file_ || next < 0) return E_FAIL;
    if (pos) *pos = static_cast<UInt64>(next);
    return S_OK;
}

class OutputFile final : public IOutStream, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_1(IOutStream)
    Z7_IFACE_COM7_IMP(ISequentialOutStream)
public:
    explicit OutputFile(fs::path path)
        : path_(std::move(path)), file_(path_, std::ios::binary | std::ios::out | std::ios::trunc) {}
    void close() {
        file_.close();
        check(static_cast<bool>(file_), "Cannot finish 7-Zip output");
    }
private:
    fs::path path_;
    std::ofstream file_;
};

Z7_COM7F_IMF(OutputFile::Write(const void* data, UInt32 size, UInt32* done)) {
    file_.write(static_cast<const char*>(data), size);
    if (done) *done = file_ ? size : 0;
    return file_ ? S_OK : E_FAIL;
}

Z7_COM7F_IMF(OutputFile::Seek(Int64 offset, UInt32 origin, UInt64* pos)) {
    if (origin > 2) return E_INVALIDARG;
    constexpr std::ios::seekdir dirs[] = {std::ios::beg, std::ios::cur, std::ios::end};
    file_.seekp(offset, dirs[origin]);
    auto next = file_.tellp();
    if (!file_ || next < 0) return E_FAIL;
    if (pos) *pos = static_cast<UInt64>(next);
    return S_OK;
}

Z7_COM7F_IMF(OutputFile::SetSize(UInt64 size)) {
    if (size > size_limit * 2) return E_INVALIDARG;
    file_.flush();
    std::error_code ec;
    fs::resize_file(path_, size, ec);
    return file_ && !ec ? S_OK : E_FAIL;
}

struct Password {
    std::wstring text;
    bool requested = false;
    HRESULT supply(BSTR* output) {
        requested = true;
        *output = nullptr;
        return text.empty() ? E_ABORT : as_bstr(text, output);
    }
};

class OpenCallback final : public IArchiveOpenCallback, public ICryptoGetTextPassword, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_2(IArchiveOpenCallback, ICryptoGetTextPassword)
public:
    explicit OpenCallback(std::wstring text) : password{std::move(text)} {}
    Password password;
};

Z7_COM7F_IMF(OpenCallback::SetTotal(const UInt64*, const UInt64*)) { return S_OK; }
Z7_COM7F_IMF(OpenCallback::SetCompleted(const UInt64*, const UInt64*)) { return S_OK; }
Z7_COM7F_IMF(OpenCallback::CryptoGetTextPassword(BSTR* value)) { return password.supply(value); }

class ContentStream final : public ISequentialOutStream, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_1(ISequentialOutStream)
public:
    ContentStream(const fs::path& path, std::string* memory, std::FILE* direct, uint64_t expected)
        : memory_(memory), direct_(direct), remaining_(expected) {
        if (!memory_ && !direct_) file_.open(path, std::ios::binary | std::ios::trunc);
    }
    bool finish() {
        if (!memory_ && !direct_) file_.close();
        return remaining_ == 0 && (memory_ || direct_ || file_);
    }
private:
    std::ofstream file_;
    std::string* memory_;
    std::FILE* direct_;
    uint64_t remaining_;
};

Z7_COM7F_IMF(ContentStream::Write(const void* data, UInt32 size, UInt32* done)) {
    if (done) *done = 0;
    if (size > remaining_) return E_FAIL;
    if (memory_) {
        try { memory_->append(static_cast<const char*>(data), size); }
        catch (...) { return E_OUTOFMEMORY; }
    } else if (direct_) {
        if (std::fwrite(data, 1, size, direct_) != size) return E_FAIL;
    } else {
        file_.write(static_cast<const char*>(data), size);
        if (!file_) return E_FAIL;
    }
    remaining_ -= size;
    if (done) *done = size;
    return S_OK;
}

class ExtractCallback final : public IArchiveExtractCallback, public ICryptoGetTextPassword, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_2(IArchiveExtractCallback, ICryptoGetTextPassword)
    Z7_IFACE_COM7_IMP(IProgress)
public:
    ExtractCallback(const std::wstring& text, const std::vector<Item>& items,
                    const std::vector<fs::path>* paths, std::string* memory, std::FILE* direct)
        : password{text}, items_(items), paths_(paths), memory_(memory), direct_(direct) {}
    Password password;
    bool wrong_password = false;
    bool failed = false;
private:
    const std::vector<Item>& items_;
    const std::vector<fs::path>* paths_;
    std::string* memory_;
    std::FILE* direct_;
    CMyComPtr<ISequentialOutStream> current_;
    ContentStream* content_ = nullptr;
};

Z7_COM7F_IMF(ExtractCallback::SetTotal(UInt64)) { return S_OK; }
Z7_COM7F_IMF(ExtractCallback::SetCompleted(const UInt64*)) { return S_OK; }
Z7_COM7F_IMF(ExtractCallback::PrepareOperation(Int32)) { return S_OK; }
Z7_COM7F_IMF(ExtractCallback::CryptoGetTextPassword(BSTR* value)) { return password.supply(value); }

Z7_COM7F_IMF(ExtractCallback::GetStream(UInt32 index, ISequentialOutStream** output, Int32 mode)) {
    *output = nullptr;
    if (index >= items_.size()) return E_INVALIDARG;
    if (mode != NArchive::NExtract::NAskMode::kExtract || items_[index].directory) return S_OK;
    try {
        content_ = new ContentStream(paths_ ? (*paths_)[index] : fs::path{}, memory_, direct_, items_[index].size);
        current_ = content_;
        current_->AddRef();
        *output = content_;
        return S_OK;
    } catch (...) {
        return E_FAIL;
    }
}

Z7_COM7F_IMF(ExtractCallback::SetOperationResult(Int32 result)) {
    using namespace NArchive::NExtract::NOperationResult;
    wrong_password = wrong_password || result == kWrongPassword;
    failed = failed || result != kOK || (content_ && !content_->finish());
    content_ = nullptr;
    current_.Release();
    return failed ? E_FAIL : S_OK;
}

class UpdateCallback final : public IArchiveUpdateCallback, public ICryptoGetTextPassword2, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_2(IArchiveUpdateCallback, ICryptoGetTextPassword2)
    Z7_IFACE_COM7_IMP(IProgress)
public:
    UpdateCallback(const std::vector<UpdateItem>& items, const std::wstring& password)
        : items_(items), password_(password) {}
private:
    const std::vector<UpdateItem>& items_;
    const std::wstring& password_;
};

class MemoryInput final : public ISequentialInStream, public CMyUnknownImp {
    Z7_IFACES_IMP_UNK_1(ISequentialInStream)
public:
    explicit MemoryInput(const std::string& input) : input_(input) {}
private:
    const std::string& input_;
    size_t position_ = 0;
};

Z7_COM7F_IMF(MemoryInput::Read(void* data, UInt32 size, UInt32* done)) {
    size_t count = std::min<size_t>(size, input_.size() - position_);
    if (count) std::memcpy(data, input_.data() + position_, count);
    position_ += count;
    if (done) *done = static_cast<UInt32>(count);
    return S_OK;
}

Z7_COM7F_IMF(UpdateCallback::SetTotal(UInt64)) { return S_OK; }
Z7_COM7F_IMF(UpdateCallback::SetCompleted(const UInt64*)) { return S_OK; }
Z7_COM7F_IMF(UpdateCallback::SetOperationResult(Int32 op)) { return op == 0 ? S_OK : E_FAIL; }

Z7_COM7F_IMF(UpdateCallback::GetUpdateItemInfo(UInt32 index, Int32* data, Int32* props, UInt32* old)) {
    if (index >= items_.size()) return E_INVALIDARG;
    const auto& item = items_[index];
    bool changed = item.memory.has_value() || !item.source.empty();
    if (data) *data = changed;
    if (props) *props = changed;
    if (old) *old = item.original;
    return S_OK;
}

Z7_COM7F_IMF(UpdateCallback::GetProperty(UInt32 index, PROPID key, PROPVARIANT* prop)) {
    if (index >= items_.size()) return E_INVALIDARG;
    *prop = PROPVARIANT{};
    const Item& item = items_[index].entry;
    switch (key) {
    case kpidPath:
        try {
            HRESULT rc = as_bstr(wide(item.name), &prop->bstrVal);
            if (rc == S_OK) prop->vt = VT_BSTR;
            return rc;
        } catch (...) { return E_INVALIDARG; }
    case kpidIsDir:
        prop->vt = VT_BOOL; prop->boolVal = item.directory ? VARIANT_TRUE : VARIANT_FALSE;
        break;
    case kpidSize:
        prop->vt = VT_UI8; prop->uhVal.QuadPart = item.size;
        break;
    case kpidAttrib:
        prop->vt = VT_UI4; prop->ulVal = item.directory ? 0x10 : 0x20;
        break;
    }
    return S_OK;
}

Z7_COM7F_IMF(UpdateCallback::GetStream(UInt32 index, ISequentialInStream** output)) {
    *output = nullptr;
    if (index >= items_.size()) return E_INVALIDARG;
    const auto& item = items_[index];
    if (item.entry.directory) return S_OK;
    try {
        if (item.memory) {
            CMyComPtr<ISequentialInStream> stream(new MemoryInput(*item.memory));
            *output = stream.Detach();
            return S_OK;
        }
        std::error_code ec;
        auto size = fs::file_size(item.source, ec);
        if (ec || size != item.entry.size) return E_FAIL;
        CMyComPtr<IInStream> stream(new InputFile(item.source));
        RINOK(stream->Seek(0, 0, nullptr))
        *output = stream.Detach();
        return S_OK;
    } catch (...) {
        return E_FAIL;
    }
}

Z7_COM7F_IMF(UpdateCallback::CryptoGetTextPassword2(Int32* defined, BSTR* value)) {
    *defined = !password_.empty();
    *value = nullptr;
    return *defined ? as_bstr(password_, value) : S_OK;
}

void write(IOutArchive* output, Format format, const fs::path& archive,
           const std::vector<UpdateItem>& items, const std::wstring& password,
           bool hide_names, unsigned level, unsigned threads) {
    auto props = settings(output);
    const wchar_t* names[] = {L"x", L"mt", format == Format::zip ? L"cu" : L"he",
                              format == Format::zip ? L"em" : L"s16m"};
    PROPVARIANT values[4]{};
    values[0].vt = VT_UI4;
    values[0].ulVal = level;
    values[1].vt = VT_UI4;
    values[1].ulVal = threads;
    values[2].vt = VT_BOOL;
    values[2].boolVal = (format == Format::zip || hide_names) ? VARIANT_TRUE : VARIANT_FALSE;
    Property encryption_method;
    UInt32 count = format == Format::zip ? 3 : 4;
    if (format == Format::zip && !password.empty()) {
        check(std::all_of(password.begin(), password.end(), [](wchar_t c) { return c >= 32 && c <= 126; }),
              "ZIP AES passwords require printable ASCII. Use 7z for a Unicode password.");
        check(as_bstr(L"AES256", &encryption_method.bstrVal) == S_OK, "Cannot configure ZIP encryption");
        encryption_method.vt = VT_BSTR;
        values[3] = encryption_method;
        ++count;
    }
    check(props->SetProperties(names, values, count) == S_OK, "Invalid 7-Zip archive settings");
    auto* file = new OutputFile(archive);
    CMyComPtr<IOutStream> stream(file);
    CMyComPtr<IArchiveUpdateCallback> callbacks(new UpdateCallback(items, password));
    check(output->UpdateItems(stream, static_cast<UInt32>(items.size()), callbacks) == S_OK,
          "7-Zip could not write the archive");
    file->close();
}
}

struct Archive::Impl {
    Format format;
    CMyComPtr<IInStream> in;
    CMyComPtr<IInArchive> archive;
    std::wstring password;
    std::vector<Item> entries;
    bool hide_names = false;

    Impl(Format type, const fs::path& source, const std::string& secret, unsigned threads)
        : format(type), password(wide(secret)) {
        handler(format, IID_IInArchive, archive);
        auto properties = settings(archive.Interface());
        const wchar_t* thread_key = L"mt";
        PROPVARIANT value{};
        value.vt = VT_UI4;
        value.ulVal = threads;
        check(properties->SetProperties(&thread_key, &value, 1) == S_OK, "Invalid 7-Zip thread settings");
        in = new InputFile(source);
        check(in->Seek(0, 0, nullptr) == S_OK, "Cannot open archive input");
        auto* callback = new OpenCallback(password);
        CMyComPtr<IArchiveOpenCallback> guard(callback);
        const UInt64 search = 0;
        HRESULT rc = archive->Open(in, &search, guard);
        hide_names = callback->password.requested;
        check(rc == S_OK, hide_names ? (password.empty() ? "Password required" : "Wrong password or damaged archive")
                                     : "Cannot open 7z or ZIP archive");
        UInt32 count = 0;
        check(archive->GetNumberOfItems(&count) == S_OK && count <= 100000, "Too many archive entries");
        entries.reserve(count);
        for (UInt32 i = 0; i < count; ++i) {
            Item entry;
            auto get = [&](PROPID key, Property& prop) {
                check(archive->GetProperty(i, key, &prop) == S_OK, "Cannot read archive entry metadata");
            };
            Property name, size, directory, encrypted, block, attrs, mode;
            get(kpidPath, name);
            check(name.vt == VT_BSTR, "Archive entry has no name");
            entry.name = utf8(name.bstrVal);
            get(kpidSize, size);
            entry.size = number(size);
            get(kpidIsDir, directory);
            entry.directory = flag(directory);
            get(kpidEncrypted, encrypted);
            entry.encrypted = flag(encrypted);
            get(kpidBlock, block);
            entry.block = static_cast<uint32_t>(number(block, new_item));
            get(kpidAttrib, attrs);
            get(kpidPosixAttrib, mode);
            auto permissions = number(mode, number(attrs) >> 16) & 0170000;
            entry.special = (permissions && permissions != 0100000 && permissions != 0040000) ||
                            (number(attrs) & 0x400);
            for (auto key : {kpidSymLink, kpidHardLink, kpidNtReparse, kpidIsAltStream, kpidIsAnti}) {
                Property prop;
                get(key, prop);
                entry.special = entry.special || flag(prop) || (prop.vt == VT_BSTR && !utf8(prop.bstrVal).empty()) ||
                                (prop.vt != VT_EMPTY && prop.vt != VT_BOOL && prop.vt != VT_BSTR);
            }
            entries.push_back(std::move(entry));
        }
    }

    ~Impl() { archive->Close(); }

    void extract(const std::vector<uint32_t>& indices, const std::vector<fs::path>* paths,
                 std::string* memory, std::FILE* direct = nullptr) const {
        if (indices.empty()) return;
        auto* callback = new ExtractCallback(password, entries, paths, memory, direct);
        CMyComPtr<IArchiveExtractCallback> guard(callback);
        HRESULT rc = archive->Extract(indices.data(), static_cast<UInt32>(indices.size()),
                                      paths || memory || direct ? 0 : 1, guard);
        if (rc == S_OK && !callback->failed) return;
        if (callback->password.requested)
            throw std::runtime_error(password.empty() ? "Password required" : "Wrong password or damaged archive");
        check(!callback->wrong_password, "Wrong password or damaged archive");
        throw std::runtime_error("7-Zip could not verify archive data");
    }
};

Archive::Archive(Format type, const fs::path& source, const std::string& password, unsigned threads)
    : impl_(std::make_unique<Impl>(type, source, password, threads)) {}
Archive::~Archive() = default;
std::vector<Item> Archive::items() const { return impl_->entries; }
bool Archive::encrypted_headers() const { return impl_->hide_names; }

void Archive::extract(const std::vector<uint32_t>& indices, const std::vector<fs::path>* paths) const {
    impl_->extract(indices, paths, nullptr);
}

std::string Archive::read(uint32_t index, uint64_t limit) const {
    check(index < impl_->entries.size() && !impl_->entries[index].directory, "Choose a file to preview");
    check(impl_->entries[index].size <= limit, "File exceeds the preview size limit");
    std::string text;
    impl_->extract({index}, nullptr, &text);
    return text;
}

void Archive::stream(uint32_t index, std::FILE* destination) const {
    check(index < impl_->entries.size() && !impl_->entries[index].directory, "Choose a file to read");
    impl_->extract({index}, nullptr, nullptr, destination);
    check(std::fflush(destination) == 0, "Cannot write file data to stdout");
}

void Archive::update(const fs::path& output, const std::vector<UpdateItem>& items,
                     bool encrypt, unsigned level, unsigned threads) const {
    CMyComPtr<IOutArchive> writer;
    check(impl_->archive.QueryInterface(IID_IOutArchive, &writer) == S_OK && writer,
          "This archive does not support updates");
    const std::wstring no_password;
    write(writer, impl_->format, output, items, encrypt ? impl_->password : no_password,
          impl_->hide_names, level, threads);
}

void create(Format format, const fs::path& output, const std::vector<UpdateItem>& items,
            const std::string& password, bool encrypt_headers, unsigned level, unsigned threads) {
    CMyComPtr<IOutArchive> writer;
    handler(format, IID_IOutArchive, writer);
    write(writer, format, output, items, wide(password), encrypt_headers, level, threads);
}
}
