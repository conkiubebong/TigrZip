// SPDX-License-Identifier: MIT OR Apache-2.0
// Thin native interoperability layer: standard archive and compression libraries.
// Application policy, CLI, TZIP header and codec selection are implemented in Tigr.
#include <archive.h>
#include <archive_entry.h>
#include <zstd.h>
#include "archive_7z.h"
#include "libzpaq.h"
#include <algorithm>
#include <array>
#include <codecvt>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <locale>
#include <locale.h>
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif
namespace fs=std::filesystem;
#ifdef _WIN32
#define TZ_API extern "C" __declspec(dllexport)
#else
#define TZ_API extern "C" __attribute__((visibility("default")))
#endif
namespace libzpaq { void error(const char* msg) { throw std::runtime_error(msg?msg:"ZPAQ failure"); } }
namespace {
using U=uint64_t;
constexpr U LIMIT=64ULL*1024*1024*1024;
constexpr size_t BUFFER=1024*1024;
#ifdef _WIN32
// Windows CLI and GUI call this ABI serially. Avoid registering C++ TLS
// destructors for a DLL whose lifetime is managed by the Tigr executable.
std::string result, error;
#else
thread_local std::string result, error;
#endif
struct Error:std::runtime_error {using std::runtime_error::runtime_error;};
#define CHECK(c,m) do { if(!(c)) throw Error(m); } while(0)
// libarchive translates entry names through the calling thread's locale.
struct ArchiveLocale {
#ifndef _WIN32
    locale_t utf8;
    locale_t previous;
    ArchiveLocale():utf8(newlocale(LC_CTYPE_MASK,"C.UTF-8",nullptr)),previous(nullptr) {
        if(!utf8) utf8=newlocale(LC_CTYPE_MASK,"en_US.UTF-8",nullptr);
        CHECK(utf8,"No UTF-8 locale available");
        previous=uselocale(utf8);
        if(!previous){
            freelocale(utf8);
            throw Error("Cannot select UTF-8 locale");
        }
    }
    ~ArchiveLocale(){uselocale(previous);freelocale(utf8);}
#endif
};
template<class F> int guard(F fn){try { error.clear(); fn(); return 0; } catch(const std::exception& e){error=e.what();return -1;} catch(...){error="Unknown native failure";return -1;}}
fs::path path(const char* s){CHECK(s && *s,"Empty path"); return fs::u8path(s);}
std::string utf(const fs::path& p){return p.u8string();}
std::string lower(std::string s){for(char& c:s) if(c>='A'&&c<='Z') c+=32;return s;}
fs::path safe(std::string n){
    CHECK(!n.empty()&&n.size()<=4096&&n.front()!='/'&&n.find('\\')==std::string::npos&&n.find(':')==std::string::npos,"Unsafe archive path");
    std::stringstream ss(n);std::string p; int depth=0;
    const std::set<std::string> device={"con","prn","aux","nul","com1","com2","com3","com4","com5","com6","com7","com8","com9","lpt1","lpt2","lpt3","lpt4","lpt5","lpt6","lpt7","lpt8","lpt9"};
    CHECK(n.back()!='/',"Invalid trailing slash");
    while(std::getline(ss,p,'/')){
      CHECK(!p.empty()&&p!="."&&p!=".."&&p.size()<=255&&p.back()!='.'&&p.back()!=' '&&++depth<=128,"Unsafe path component");
      CHECK(!device.count(lower(p.substr(0,p.find('.')))),"Reserved path component");
      for(unsigned char c:p) CHECK(c>=32 && c!=127 && std::string("<>\"|?*").find(char(c))==std::string::npos,"Unsafe path character");
    }
    return fs::u8path(n);
}
fs::path scratch(const fs::path& parent){
    std::random_device rd;
    for(int i=0;i<64;i++){
      auto p=parent/("tigrzip-stage-"+std::to_string(rd())+"-"+std::to_string(rd()));
      std::error_code ec;if(fs::create_directory(p,ec)){
#ifndef _WIN32
        fs::permissions(p,fs::perms::owner_all,fs::perm_options::replace);
#endif
        return p;
      }
    }
    throw Error("Unable to reserve temporary directory");
}
struct Temp {fs::path p; explicit Temp(const fs::path& dir):p(scratch(dir)){} ~Temp(){std::error_code ec;fs::remove_all(p,ec);}};
std::ifstream infile(const fs::path& p,U offset=0){std::ifstream f(p,std::ios::binary);CHECK(f,"Cannot open input");if(offset){f.seekg(std::streamoff(offset));CHECK(f,"Cannot seek input");}return f;}
std::ofstream outfile(const fs::path& p){std::ofstream f(p,std::ios::binary|std::ios::trunc);CHECK(f,"Cannot open output");return f;}
void write_bytes(std::ostream& f,const char* b,size_t n){f.write(b,std::streamsize(n));CHECK(f,"Write failed");}
void close(std::ofstream& f){f.close();CHECK(f,"Closing output failed");}
void copy(std::istream& in,std::ostream& out,U max=LIMIT){
    std::vector<char>b(BUFFER);U total=0;while(in){in.read(b.data(),b.size());auto n=in.gcount();if(n){total+=U(n);CHECK(total<=max,"Output limit exceeded");write_bytes(out,b.data(),size_t(n));}}CHECK(in.eof(),"Read failed");
}
struct ZReader:libzpaq::Reader{std::istream& f;explicit ZReader(std::istream& p):f(p){}int get() override {int c=f.get();if(c<0&&!f.eof())throw Error("ZPAQ input failure");return c;}int read(char* b,int n)override{f.read(b,n);if(f.bad())throw Error("ZPAQ input failure");return int(f.gcount());}};
struct ZWriter:libzpaq::Writer{std::ostream& f;U total=0,cap;ZWriter(std::ostream& p,U max):f(p),cap(max){}void put(int c)override{char b=char(c);write(&b,1);}void write(const char* b,int n)override{CHECK(n>=0&&U(n)<=cap-total,"ZPAQ output limit exceeded");total+=U(n);write_bytes(f,b,size_t(n));}};
void zcheck(size_t r){if(ZSTD_isError(r))throw Error(ZSTD_getErrorName(r));}
void zstd_encode(std::istream& in,std::ostream& out,int level){
    auto c=ZSTD_createCCtx();CHECK(c,"Zstd allocation failed");try{zcheck(ZSTD_CCtx_setParameter(c,ZSTD_c_compressionLevel,std::max(1,std::min(19,level))));
    std::vector<char>b(ZSTD_CStreamInSize()),o(ZSTD_CStreamOutSize());bool end=false;
    while(!end){in.read(b.data(),b.size());CHECK(!in.bad(),"Read failed");auto n=in.gcount();end=in.eof();ZSTD_inBuffer ib{b.data(),size_t(n),0};
      size_t remaining;do{ZSTD_outBuffer ob{o.data(),o.size(),0};remaining=ZSTD_compressStream2(c,&ob,&ib,end?ZSTD_e_end:ZSTD_e_continue);zcheck(remaining);write_bytes(out,o.data(),ob.pos);}while(ib.pos<ib.size||(end&&remaining));}
    }catch(...){ZSTD_freeCCtx(c);throw;}ZSTD_freeCCtx(c);
}
void zstd_decode(std::istream& in,std::ostream& out,U cap){
    auto d=ZSTD_createDCtx();CHECK(d,"Zstd allocation failed");try{
    zcheck(ZSTD_DCtx_setParameter(d,ZSTD_d_windowLogMax,27));
    std::vector<char>b(ZSTD_DStreamInSize()),o(ZSTD_DStreamOutSize());U total=0;size_t remaining=1;bool seen=false;
    while(in){in.read(b.data(),b.size());CHECK(!in.bad(),"Read failed");ZSTD_inBuffer ib{b.data(),size_t(in.gcount()),0};while(ib.pos<ib.size){seen=true;ZSTD_outBuffer ob{o.data(),o.size(),0};remaining=ZSTD_decompressStream(d,&ob,&ib);zcheck(remaining);CHECK(ob.pos<=cap-total,"Zstd output limit exceeded");total+=ob.pos;write_bytes(out,o.data(),ob.pos);}}CHECK(seen&&remaining==0,"Truncated zstd frame");
    }catch(...){ZSTD_freeDCtx(d);throw;}ZSTD_freeDCtx(d);
}
void archeck(archive* a,int rc){if(rc<ARCHIVE_OK)throw Error(archive_error_string(a)?archive_error_string(a):"Archive error");}
struct Reader{archive* a=archive_read_new();Reader(){CHECK(a,"Allocate archive reader failed");}~Reader(){archive_read_free(a);}};
struct Writer{archive* a=archive_write_new();Writer(){CHECK(a,"Allocate archive writer failed");}~Writer(){archive_write_free(a);}};
struct Entry{archive_entry* e=archive_entry_new();Entry(){CHECK(e,"Allocate archive entry failed");}~Entry(){archive_entry_free(e);}};
void open_read(archive* a,const fs::path& p){
    archeck(a,archive_read_support_format_all(a));archeck(a,archive_read_support_filter_all(a));
#ifdef _WIN32
    archeck(a,archive_read_open_filename_w(a,p.c_str(),BUFFER));
#else
    archeck(a,archive_read_open_filename(a,p.c_str(),BUFFER));
#endif
}
void open_write(archive* a,const fs::path& p){
#ifdef _WIN32
    archeck(a,archive_write_open_filename_w(a,p.c_str()));
#else
    archeck(a,archive_write_open_filename(a,p.c_str()));
#endif
}
struct PackState {
    std::set<std::string> names;
    U total=0;
    size_t count=0;
    fs::path excluded;
    std::vector<char> buffer=std::vector<char>(BUFFER);
};
void add(archive* a,const fs::path& source,const std::string& name,PackState& st){
    safe(name);CHECK(++st.count<=100000&&st.names.insert(lower(name)).second,"Too many or duplicate input names");
    auto status=fs::symlink_status(source);
    CHECK(!fs::is_symlink(status),"Input links are unsupported");
    bool dir=fs::is_directory(status);CHECK(dir||fs::is_regular_file(status),"Input is not a regular file");
    U size=dir?0:fs::file_size(source);CHECK(size<=LIMIT-st.total,"Input size limit");st.total+=size;
    Entry e;
#ifdef _WIN32
    archive_entry_copy_pathname_w(e.e,fs::u8path(name).c_str());
#else
    archive_entry_set_pathname_utf8(e.e,name.c_str());
#endif
    archive_entry_set_filetype(e.e,dir?AE_IFDIR:AE_IFREG);
    archive_entry_set_perm(e.e,dir?0755:0644);
    archive_entry_set_size(e.e,size);
    archeck(a,archive_write_header(a,e.e));
    if(!dir){
        auto in=infile(source);
        U written=0;
        while(in){
            in.read(st.buffer.data(),st.buffer.size());
            auto n=in.gcount();
            if(n){
                written+=U(n);
                CHECK(written<=size,"Input changed");
                CHECK(archive_write_data(a,st.buffer.data(),size_t(n))==n,"Archive short write");
            }
        }
        CHECK(in.eof()&&written==size,"Input changed");
    }
    archeck(a,archive_write_finish_entry(a));
    if(dir){std::vector<fs::path> children;for(auto& child:fs::directory_iterator(source))children.push_back(child.path());std::sort(children.begin(),children.end());for(auto& p:children)add(a,p,name+"/"+utf(p.filename()),st);}
}
void pack(const fs::path& out,int format,const std::string& inputs,const std::string& excluded){
    ArchiveLocale locale;
    CHECK(!fs::exists(out),"Archive output exists");Writer w;
    if(format==0) archeck(w.a,archive_write_set_format_pax_restricted(w.a));
    else if(format==1){
        archeck(w.a,archive_write_set_format_zip(w.a));
        archeck(w.a,archive_write_set_format_option(w.a,"zip","hdrcharset","UTF-8"));
    }
    else if(format==2){
        archeck(w.a,archive_write_set_format_7zip(w.a));
        archeck(w.a,archive_write_set_format_option(w.a,"7zip","compression","lzma2"));
    }
    else if(format==3){archeck(w.a,archive_write_set_format_pax_restricted(w.a));archeck(w.a,archive_write_add_filter_gzip(w.a));}
    else throw Error("Unknown archive type");
    PackState st;st.excluded=fs::weakly_canonical(fs::u8path(excluded.empty()?utf(out):excluded));
    // Refuse an input folder containing the staging output: it would archive itself.
    std::stringstream check_inputs(inputs);std::string item;
    auto abs_out=fs::weakly_canonical(out);
    while(std::getline(check_inputs,item,'\n')){
        auto source=fs::weakly_canonical(fs::absolute(fs::u8path(item)));
        CHECK(source!=st.excluded,"Output lies inside input");
        if(fs::is_directory(source)) {
            auto relative=abs_out.lexically_relative(source);
            CHECK(relative.empty() || *relative.begin()=="..", "Archive stage is inside input folder; choose a separate output location");
            auto output_relative=st.excluded.lexically_relative(source);
            CHECK(output_relative.empty() || *output_relative.begin()=="..","Output lies inside input");
        }
    }
    open_write(w.a,out);
    std::stringstream ss(inputs);
    while(std::getline(ss,item,'\n')){CHECK(!item.empty(),"Empty input");auto p=fs::absolute(fs::u8path(item)).lexically_normal();while(p.filename().empty()&&p.has_parent_path()&&p.parent_path()!=p)p=p.parent_path();add(w.a,p,utf(p.filename()),st);}
    CHECK(st.count>0,"No inputs");archeck(w.a,archive_write_close(w.a));
}
void scan_data(archive* reader, archive_entry* entry, U size, std::ofstream* output){
    // Sparse entries use the byte-stream API so libarchive expands the holes.
    if(archive_entry_sparse_count(entry)>0){
        std::vector<char> bytes(BUFFER);
        U total=0;
        for(;;){
            auto count=archive_read_data(reader,bytes.data(),bytes.size());
            CHECK(count>=0,archive_error_string(reader)?archive_error_string(reader):"Archive decode failed");
            if(count==0) break;
            CHECK(U(count)<=size-total,"Decoded size exceeds header");
            total+=U(count);
            if(output) write_bytes(*output,bytes.data(),size_t(count));
        }
        CHECK(total==size,"Decoded size mismatch");
        return;
    }
    U total=0;
    for(;;){
        const void* bytes=nullptr;
        size_t count=0;
        la_int64_t offset=0;
        int status=archive_read_data_block(reader,&bytes,&count,&offset);
        if(status==ARCHIVE_EOF) break;
        archeck(reader,status);
        CHECK(offset>=0&&U(offset)==total,"Unexpected archive data offset");
        CHECK(count<=size-total,"Decoded size exceeds header");
        total+=count;
        if(output&&count) write_bytes(*output,static_cast<const char*>(bytes),count);
    }
    CHECK(total==size,"Decoded size mismatch");
}
void scan(const fs::path& src,const fs::path* root,int mode){
    ArchiveLocale locale;
    fs::path created_parent;
    Reader r;open_read(r.a,src);archive_entry* e=nullptr;std::set<std::string> names,files;U total=0;size_t count=0;result.clear();
    for(;;){int rc=archive_read_next_header(r.a,&e);if(rc==ARCHIVE_EOF)break;archeck(r.a,rc);
      CHECK(++count<=100000,"Too many entries");const char* raw=archive_entry_pathname_utf8(e);if(!raw)raw=archive_entry_pathname(e);CHECK(raw,"Missing name");
      std::string n(raw);while(n.size()>2&&n.compare(0,2,"./")==0)n.erase(0,2);while(!n.empty()&&n.back()=='/')n.pop_back();
      auto ft=archive_entry_filetype(e);bool dir=ft==AE_IFDIR;if(n=="."&&dir)continue;
      CHECK(dir||ft==AE_IFREG,"Archive links and special files are unsupported");CHECK(!archive_entry_hardlink(e)&&!archive_entry_symlink(e),"Archive links are unsupported");
      auto rel=safe(n);auto nk=lower(n);CHECK(names.insert(nk).second,"Duplicate or case-conflicting entry");if(!dir)files.insert(nk);
      auto size=archive_entry_size(e);CHECK(size>=0&&U(size)<=LIMIT-total,"Archive exceeds size limit");total+=U(size);
      if(mode==0){auto line=std::string(dir?"DIR ":"FILE ")+std::to_string(size)+"  "+n+"\n";CHECK(result.size()+line.size()<16*1024*1024,"Listing exceeds display limit");result+=line;continue;}
      if(dir){if(root)fs::create_directories(*root/rel);continue;}
      std::ofstream f;if(root){
          auto dst=*root/rel;
          auto parent=dst.parent_path();
          if(parent!=created_parent){
              fs::create_directories(parent);
              created_parent=parent;
          }
          CHECK(!fs::exists(dst),"Output entry conflict");
          f=outfile(dst);
      }
      scan_data(r.a,e,U(size),root?&f:nullptr);
      if(root) close(f);
    }
    for(auto& n:names){for(size_t i=n.find('/');i!=std::string::npos;i=n.find('/',i+1))CHECK(!files.count(n.substr(0,i)),"File used as directory");}
    archeck(r.a,archive_read_close(r.a));
}
void publish_new(const fs::path& tmp,const fs::path& output){CHECK(!fs::exists(output)&&!fs::is_symlink(fs::symlink_status(output)),"Destination already exists");fs::create_hard_link(tmp,output);}
}
namespace {
using seven_zip::Archive;
using seven_zip::Format;
using seven_zip::Item;
using seven_zip::UpdateItem;
constexpr U threaded_size = 32ULL << 20;
constexpr unsigned max_parts = 10000;

bool ends(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

Format seven_format(const fs::path& source) {
    auto ext = lower(utf(source.extension()));
    if (ext == ".zip") return Format::zip;
    CHECK(ext == ".7z", "Use a ZIP or 7z archive");
    return Format::seven;
}

unsigned threads_for(int requested, U bytes) {
    CHECK(requested >= 0 && requested <= 32, "Threads must be 1..32, or auto");
    if (requested) return static_cast<unsigned>(requested);
    if (bytes < threaded_size) return 1;
    unsigned jobs = std::clamp(std::thread::hardware_concurrency(), 1U, 8U);
    U available = 0;
#ifdef _WIN32
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) available = memory.ullAvailPhys;
#elif defined(_SC_AVPHYS_PAGES)
    auto pages = sysconf(_SC_AVPHYS_PAGES);
    auto page_size = sysconf(_SC_PAGESIZE);
    if (pages > 0 && page_size > 0) available = U(pages) * U(page_size);
#endif
    auto memory_jobs = available ? std::clamp(available / (U(256) << 20), U(1), U(8)) : U(2);
    return std::min(jobs, static_cast<unsigned>(memory_jobs));
}

std::vector<std::string> split_lines(const std::string& text) {
    std::istringstream stream(text);
    std::vector<std::string> lines;
    for (std::string line; std::getline(stream, line);) {
        CHECK(!line.empty(), "Empty path");
        lines.push_back(std::move(line));
    }
    CHECK(!lines.empty(), "Choose at least one path");
    return lines;
}

bool under(const fs::path& file, const fs::path& directory) {
    auto part = file.begin();
    for (const auto& head : directory) {
        if (part == file.end()) return false;
#ifdef _WIN32
        if (lower(utf(*part)) != lower(utf(head))) return false;
#else
        if (*part != head) return false;
#endif
        ++part;
    }
    return true;
}

void gather(const fs::path& source, const std::string& name, std::vector<UpdateItem>& items, U& total) {
    safe(name);
    const auto status = fs::symlink_status(source);
    bool directory = fs::is_directory(status);
    CHECK(directory || fs::is_regular_file(status), "Input must be a regular file or directory");
    U size = directory ? 0 : fs::file_size(source);
    CHECK(items.size() < 100000 && size <= LIMIT - total, "Archive input limit exceeded");
    items.push_back({{name, size, directory}, seven_zip::new_item, source});
    total += size;
    if (directory) {
        std::vector<fs::path> children;
        for (const auto& child : fs::directory_iterator(source)) children.push_back(child.path());
        std::sort(children.begin(), children.end());
        for (const auto& child : children) gather(child, name + "/" + utf(child.filename()), items, total);
    }
}

std::vector<UpdateItem> gather_sources(const std::string& sources, const fs::path& archive, U& total) {
    std::vector<UpdateItem> items;
    auto target = fs::weakly_canonical(archive);
    for (const auto& line : split_lines(sources)) {
        auto source = fs::absolute(fs::u8path(line)).lexically_normal();
        if (!source.has_filename() && source.has_relative_path()) source = source.parent_path();
        auto canonical = fs::weakly_canonical(source);
        CHECK(!under(target, canonical), "Archive output lies inside its input");
        gather(source, utf(source.filename()), items, total);
    }
    return items;
}

struct NameIndex {
    std::map<std::string, uint32_t> names;
    std::set<std::string> files;
    U total = 0;

    void insert(const Item& item, uint32_t index) {
        safe(item.name);
        CHECK(!item.special, "Archive links and special files are unsupported");
        CHECK(item.size <= LIMIT - total, "Archive exceeds size limit");
        total += item.size;
        auto key = lower(item.name);
        CHECK(names.emplace(key, index).second, "Duplicate or conflicting archive names");
        if (!item.directory) files.insert(std::move(key));
    }
    void finish() const {
        for (const auto& entry : names) {
            const auto& key = entry.first;
            for (size_t pos = key.find('/'); pos != std::string::npos; pos = key.find('/', pos + 1))
                CHECK(!files.count(key.substr(0, pos)), "Archive file used as a directory");
        }
    }
};

NameIndex checked_items(std::vector<Item>& items) {
    NameIndex index;
    for (uint32_t i = 0; i < items.size(); ++i) {
        auto& item = items[i];
        // 7-Zip's archives use both separators. Normalize before the same
        // component validation used by the existing extractor.
        std::replace(item.name.begin(), item.name.end(), '\\', '/');
        if (item.directory && ends(item.name, "/")) item.name.pop_back();
        index.insert(item, i);
    }
    index.finish();
    return index;
}

void validate_updates(const std::vector<UpdateItem>& items) {
    CHECK(items.size() <= 100000, "Too many archive entries");
    NameIndex index;
    for (uint32_t i = 0; i < items.size(); ++i) index.insert(items[i].entry, i);
    index.finish();
}

std::string part_suffix(unsigned i) {
    auto n = std::to_string(i);
    return "." + std::string(n.size() < 3 ? 3 - n.size() : 0, '0') + n;
}

fs::path part_path(fs::path base, unsigned i) {
    base += part_suffix(i);
    return base;
}

std::map<unsigned, fs::path> find_parts(const fs::path& base) {
    std::map<unsigned, fs::path> parts;
    auto prefix = lower(utf(base.filename())) + ".";
    for (const auto& entry : fs::directory_iterator(base.parent_path())) {
        auto name = lower(utf(entry.path().filename()));
        if (name.compare(0, prefix.size(), prefix) != 0) continue;
        auto suffix = name.substr(prefix.size());
        if (suffix.size() < 3 || suffix.size() > 5 ||
            suffix.find_first_not_of("0123456789") != std::string::npos) continue;
        auto index = static_cast<unsigned>(std::stoul(suffix));
        if (index == 0 || index > max_parts || suffix != part_suffix(index).substr(1)) continue;
        CHECK(parts.emplace(index, entry.path()).second, "Conflicting archive volumes");
    }
    return parts;
}

void split_publish(const fs::path& source, const fs::path& base, U volume, const fs::path& stage) {
    auto size = fs::file_size(source);
    U count = (size + volume - 1) / volume;
    CHECK(count && count <= max_parts, "Too many volumes for this split size");
    CHECK(find_parts(base).empty(), "An archive volume already exists");
    auto input = infile(source);
    std::vector<char> buffer(BUFFER);
    for (unsigned i = 1; i <= count; ++i) {
        auto output = outfile(stage / std::to_string(i));
        for (U left = std::min(volume, size); left > 0;) {
            auto chunk = static_cast<std::streamsize>(std::min<U>(left, buffer.size()));
            input.read(buffer.data(), chunk);
            CHECK(input.gcount() == chunk, "Could not read archive volume data");
            write_bytes(output, buffer.data(), static_cast<size_t>(chunk));
            left -= static_cast<U>(chunk);
            size -= static_cast<U>(chunk);
        }
        close(output);
    }
    unsigned next = 1;
    try {
        // Publish .001 last so readers never discover a half-published set.
        for (next = 2; next <= count; ++next)
            publish_new(stage / std::to_string(next), part_path(base, next));
        publish_new(stage / "1", part_path(base, 1));
    } catch (...) {
        while (next > 2) {
            --next;
            std::error_code ec;
            auto published = part_path(base, next);
            if (fs::equivalent(published, stage / std::to_string(next), ec))
                fs::remove(published, ec);
        }
        throw;
    }
}

void join_parts(const fs::path& base, const fs::path& joined) {
    auto parts = find_parts(base);
    CHECK(parts.count(1), "Open volume .001 with the other parts in the same folder");
    CHECK(parts.size() == parts.rbegin()->first, "An archive volume is missing");
    auto chunk = fs::file_size(parts.begin()->second);
    U total = 0;
    auto combined = outfile(joined);
    for (const auto& part : parts) {
        const auto& file = part.second;
        CHECK(fs::is_regular_file(fs::symlink_status(file)), "Invalid archive volume");
        auto size = fs::file_size(file);
        CHECK(size > 0 && size <= chunk && (part.first == parts.size() || size == chunk) &&
              size <= LIMIT * 2 - total, "An archive volume has an invalid size");
        auto input = infile(file);
        copy(input, combined, size);
        total += size;
    }
    close(combined);
}

struct SevenSource {
    fs::path source;
    Format format;
    std::unique_ptr<Temp> temp;

    explicit SevenSource(const fs::path& file) : source(fs::absolute(file)) {
        auto ext = lower(utf(source.extension()));
        if (ext == ".001") {
            auto base = source;
            base.replace_extension();
            format = seven_format(base);
            temp = std::make_unique<Temp>(fs::temp_directory_path());
            source = temp->p / "joined";
            join_parts(base, source);
        } else {
            format = seven_format(source);
            CHECK(fs::is_regular_file(fs::symlink_status(source)), "Archive must be a regular file");
        }
    }
};

std::vector<uint32_t> all_indices(size_t count) {
    std::vector<uint32_t> indices(count);
    std::iota(indices.begin(), indices.end(), 0U);
    return indices;
}

std::vector<std::vector<uint32_t>> plan_decode(Format format, const std::vector<Item>& items, unsigned threads) {
    std::map<uint32_t, std::pair<U, std::vector<uint32_t>>> blocks;
    for (uint32_t i = 0; i < items.size(); ++i) {
        const auto& entry = items[i];
        if (entry.directory) continue;
        auto& block = blocks[format == Format::zip ? i : entry.block];
        block.first += entry.size;
        block.second.push_back(i);
    }
    std::vector<std::pair<U, std::vector<uint32_t>>> groups;
    for (auto& block : blocks) groups.push_back(std::move(block.second));
    std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::vector<uint32_t>> plan(std::min<size_t>(threads, groups.size()));
    std::vector<U> loads(plan.size());
    for (auto& group : groups) {
        auto worker = static_cast<size_t>(std::min_element(loads.begin(), loads.end()) - loads.begin());
        // Keep zero-length items on an existing worker without opening copies.
        loads[worker] += std::max<U>(group.first, 1);
        plan[worker].insert(plan[worker].end(), group.second.begin(), group.second.end());
    }
    for (auto& batch : plan) std::sort(batch.begin(), batch.end());
    return plan;
}

void advanced_decode(const SevenSource& source, Archive& reader, const std::string& password,
                     const std::vector<Item>& items, const std::vector<fs::path>* paths, unsigned threads) {
    if (threads <= 1) {
        reader.extract(all_indices(items.size()), paths);
        return;
    }
    auto plan = plan_decode(source.format, items, threads);
    if (plan.size() <= 1) {
        Archive decoder(source.format, source.source, password, threads);
        decoder.extract(all_indices(items.size()), paths);
        return;
    }
    std::vector<std::future<void>> jobs;
    for (const auto& batch : plan) {
        jobs.push_back(std::async(std::launch::async, [&, indices = batch] {
            Archive local(source.format, source.source, password, 1);
            local.extract(indices, paths);
        }));
    }
    for (auto& job : jobs) job.get();
}

void stage_extract_publish(Temp& stage, const fs::path& target) {
    auto restored = stage.p / "files";
    CHECK(fs::create_directory(target), "Extraction destination exists");
    try {
        for (const auto& file : fs::directory_iterator(restored))
            fs::rename(file.path(), target / file.path().filename());
    } catch (...) {
        fs::remove_all(target);
        throw;
    }
}

void operate_seven(const fs::path& input, int mode, const std::string& value,
                   const std::string& password, int requested) {
    SevenSource source(input);
    Archive archive(source.format, source.source, password, requested ? threads_for(requested, 0) : 1);
    auto items = archive.items();
    auto index = checked_items(items);
    result.clear();
    if (mode == 0) {
        for (const auto& item : items) {
            result += (item.directory ? "DIR " : "FILE ") + std::to_string(item.size) + "  " + item.name + "\n";
            CHECK(result.size() < 16 * 1024 * 1024, "Listing exceeds display limit");
        }
        return;
    }
    auto threads = threads_for(requested, index.total);
    if (mode == 1) {
        advanced_decode(source, archive, password, items, nullptr, threads);
        return;
    }
    if (mode == 3 || mode == 4) {
        safe(value);
        auto selected = index.names.find(lower(value));
        CHECK(selected != index.names.end(), "Archive entry not found");
        if (mode == 3) {
            result = archive.read(selected->second, 256ULL << 10);
            CHECK(result.find('\0') == std::string::npos, "Preview is available for text files");
            try { std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.from_bytes(result); }
            catch (const std::range_error&) { throw Error("Preview requires UTF-8 text"); }
        } else {
#ifdef _WIN32
            CHECK(_setmode(_fileno(stdout), _O_BINARY) != -1, "Cannot configure binary stdout");
#endif
            archive.stream(selected->second, stdout);
        }
        return;
    }
    CHECK(mode == 2, "Unknown archive operation");
    auto target = fs::absolute(path(value.c_str()));
    CHECK(!fs::exists(fs::symlink_status(target)), "Extraction destination exists");
    Temp stage(target.parent_path());
    auto restored = stage.p / "files";
    fs::create_directory(restored);
    std::vector<fs::path> outputs;
    outputs.reserve(items.size());
    for (const auto& item : items) {
        outputs.push_back(restored / safe(item.name));
        const auto& output = outputs.back();
        fs::create_directories(item.directory ? output : output.parent_path());
    }
    advanced_decode(source, archive, password, items, &outputs, threads);
    stage_extract_publish(stage, target);
}

void replace_archive(const fs::path& temp, const fs::path& archive) {
#ifdef _WIN32
    CHECK(MoveFileExW(temp.c_str(), archive.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
          "Cannot replace the open archive");
#else
    fs::rename(temp, archive);
#endif
}

struct EditLock {
    fs::path lock;
    explicit EditLock(const fs::path& archive) : lock(archive) {
        lock += ".tigrzip-lock";
        CHECK(fs::create_directory(lock), "Another TigrZip edit is in progress");
    }
    ~EditLock() { std::error_code ec; fs::remove(lock, ec); }
};

void edit_seven(const fs::path& input, int mode, const std::string& paths, const std::string& replacement,
                const std::string& password, unsigned level, int requested) {
    auto target = fs::absolute(input).lexically_normal();
    auto format = seven_format(target);
    CHECK(fs::is_regular_file(fs::symlink_status(target)), "Archive must be a regular file");
    EditLock lock(target);
    auto initial_time = fs::last_write_time(target);
    auto initial_size = fs::file_size(target);
    Temp stage(target.parent_path());
    auto output = stage.p / "updated";
    {
        Archive archive(format, target, password, 1);
        auto items = archive.items();
        auto index = checked_items(items);
        bool encrypt = archive.encrypted_headers() || std::any_of(items.begin(), items.end(), [](const auto& item) { return item.encrypted; });
        if (encrypt) {
            CHECK(!password.empty(), "Password required");
            archive.extract(all_indices(items.size()), nullptr);
        }
        std::vector<UpdateItem> updates;
        updates.reserve(items.size());
        for (uint32_t i = 0; i < items.size(); ++i) updates.push_back({items[i], i, {}});
        U added = 0;
        if (mode == 0) {
            auto inputs = gather_sources(paths, target, added);
            validate_updates(inputs);
            for (auto& item : inputs) {
                auto old = index.names.find(lower(item.entry.name));
                if (old == index.names.end()) {
                    updates.push_back(std::move(item));
                } else {
                    auto& previous = updates[old->second];
                    CHECK(previous.entry.directory == item.entry.directory, "Cannot replace a file with a folder or vice versa");
                    if (!previous.entry.directory) {
                        item.original = previous.original;
                        item.entry.name = previous.entry.name;
                        previous = std::move(item);
                    }
                }
            }
        } else if (mode == 1) {
            std::set<std::string> removed;
            for (const auto& name : split_lines(paths)) {
                safe(name);
                auto key = lower(name);
                CHECK(index.names.count(key), "Archive entry not found");
                removed.insert(std::move(key));
            }
            updates.erase(std::remove_if(updates.begin(), updates.end(), [&](const auto& item) {
                auto name = lower(item.entry.name);
                if (removed.count(name)) return true;
                for (auto pos = name.find('/'); pos != std::string::npos; pos = name.find('/', pos + 1))
                    if (removed.count(name.substr(0, pos))) return true;
                return false;
            }), updates.end());
        } else {
            CHECK(mode == 2 || mode == 3, "Unknown archive edit");
            safe(paths);
            auto selected = index.names.find(lower(paths));
            CHECK(selected != index.names.end() && !items[selected->second].directory, "Choose an existing file to replace");
            auto& item = updates[selected->second];
            if (mode == 3) {
                CHECK(replacement.size() <= (256ULL << 10), "Edited text exceeds the preview size limit");
                item.memory = replacement;
                item.entry.size = replacement.size();
            } else {
                auto source = fs::absolute(path(replacement.c_str()));
                CHECK(!fs::equivalent(source, target), "The replacement is the archive itself");
                CHECK(fs::is_regular_file(fs::symlink_status(source)), "Replacement must be a regular file");
                item.source = source;
                item.entry.size = fs::file_size(source);
            }
            added = item.entry.size;
        }
        validate_updates(updates);
        archive.update(output, updates, encrypt, level, threads_for(requested, std::max(index.total, added)));
        Archive verified(format, output, password, 1);
        auto written = verified.items();
        checked_items(written);
        verified.extract(all_indices(written.size()), nullptr);
    }
    CHECK(fs::file_size(target) == initial_size && fs::last_write_time(target) == initial_time,
          "Archive changed during the update");
    replace_archive(output, target);
}
}

TZ_API const char* tz_error(){return error.c_str();}
TZ_API const char* tz_result(){return result.c_str();}
TZ_API void tz_print_error(const char* message) {
    std::fprintf(stderr, "TigrZip error: %s\n", message);
}
TZ_API int tz_temp(){return guard([]{result=utf(scratch(fs::temp_directory_path()));});}
TZ_API int tz_cleanup(const char* p){return guard([&]{auto d=path(p);CHECK(d.filename().u8string().rfind("tigrzip-stage-",0)==0&&fs::weakly_canonical(d.parent_path())==fs::weakly_canonical(fs::temp_directory_path()),"Invalid stage");fs::remove_all(d);});}
TZ_API int64_t tz_size(const char* p){try{auto n=fs::file_size(path(p));if(n>LIMIT*2)return -1;return int64_t(n);}catch(...){return -1;}}
TZ_API int tz_pack(const char* p,int format,const char* list,const char* excluded){return guard([&]{pack(path(p),format,list,excluded?excluded:"");});}
TZ_API int tz_standard_create(const char* p,int format,const char* list){return guard([&]{auto o=fs::absolute(path(p));CHECK(!fs::exists(o),"Destination already exists");Temp t(o.parent_path());pack(t.p/"data",format,list,utf(o));publish_new(t.p/"data",o);});}
TZ_API int tz_archive_op(const char* p,int mode,const char* dest){return guard([&]{if(mode==0||mode==1)scan(path(p),nullptr,mode);else{CHECK(mode==2,"Unknown operation");auto o=fs::absolute(path(dest));CHECK(!fs::exists(o),"Extraction destination exists");Temp t(o.parent_path());auto root=t.p/"files";fs::create_directory(root);scan(path(p),&root,2);CHECK(fs::create_directory(o),"Destination exists");try{for(auto& e:fs::directory_iterator(root))fs::rename(e.path(),o/e.path().filename());}catch(...){fs::remove_all(o);throw;}}});}
TZ_API int tz_seven_op(const char* source, int mode, const char* value, const char* password, int threads) {
    return guard([&] { operate_seven(path(source), mode, value, password, threads); });
}
TZ_API int tz_seven_create(const char* output, const char* sources, const char* password,
                           int hide_names, int level, int threads, int64_t volume) {
    return guard([&] {
        auto target = fs::absolute(path(output));
        auto type = seven_format(target);
        CHECK(!fs::exists(fs::symlink_status(target)), "Destination already exists");
        CHECK(volume == 0 || (volume >= 1024 && U(volume) <= LIMIT), "Volume size must be 1 KiB..64 GiB");
        CHECK(!hide_names || (type == Format::seven && *password), "Encrypted names require a 7z password");
        U total = 0;
        auto items = gather_sources(sources, target, total);
        validate_updates(items);
        Temp stage(target.parent_path());
        auto data = stage.p / "archive";
        // Keep the low-overhead legacy writers for small, plain archives.
        if (!*password && !threads && !volume && total < threaded_size) {
            pack(data, type == Format::zip ? 1 : 2, sources, utf(target));
        } else {
            seven_zip::create(type, data, items, password, hide_names != 0, level, threads_for(threads, total));
        }
        if (volume) split_publish(data, target, U(volume), stage.p);
        else publish_new(data, target);
    });
}
TZ_API int tz_seven_edit(const char* archive, int mode, const char* paths, const char* replacement,
                         const char* password, int level, int threads) {
    return guard([&] { edit_seven(path(archive), mode, paths, replacement, password, level, threads); });
}
TZ_API const char* tz_read_secret(const char* name) {
    auto ok = guard([&] {
        auto p = path(name);
        CHECK(fs::is_regular_file(fs::status(p)) && fs::file_size(p) <= 4096, "Cannot read password file");
        auto stream = infile(p);
        std::string value(4097, '\0');
        stream.read(value.data(), value.size());
        CHECK(stream.eof() && !stream.bad(), "Cannot read password file");
        value.resize(static_cast<size_t>(stream.gcount()));
        if (ends(value, "\n")) value.pop_back();
        if (ends(value, "\r")) value.pop_back();
        CHECK(!value.empty() && value.find('\0') == std::string::npos &&
              value.find('\n') == std::string::npos && value.find('\r') == std::string::npos,
              "Password file must contain one nonempty UTF-8 line");
        result = std::move(value);
    });
    return ok == 0 ? result.c_str() : nullptr;
}
TZ_API int tz_encode(int codec,const char* source,const char* output,int level){return guard([&]{auto in=infile(path(source));auto out=outfile(path(output));
    if(codec==0)copy(in,out);else if(codec==1)zstd_encode(in,out,level);else if(codec==2){ZReader r(in);ZWriter w(out,LIMIT);auto m=std::to_string(std::clamp(level,1,5));libzpaq::compress(&r,&w,m.c_str());}else throw Error("Unknown codec");close(out);});}
TZ_API int tz_decode(int codec,const char* source,int64_t offset,const char* output,int64_t expected){return guard([&]{CHECK(offset>=0&&expected>=0&&U(expected)<=LIMIT,"Invalid decode limit");auto in=infile(path(source),U(offset));auto out=outfile(path(output));if(codec==0)copy(in,out,U(expected));else if(codec==1)zstd_decode(in,out,U(expected));else if(codec==2){ZReader r(in);ZWriter w(out,U(expected));libzpaq::decompress(&r,&w);}else throw Error("Unknown codec");close(out);CHECK(fs::file_size(path(output))==U(expected),"Decoded size mismatch");});}
TZ_API int tz_hash(const char* source,unsigned char* out){return guard([&]{CHECK(out,"Null hash");auto in=infile(path(source));libzpaq::SHA256 h;std::vector<char>b(BUFFER);while(in){in.read(b.data(),b.size());auto n=in.gcount();for(std::streamsize i=0;i<n;++i)h.put(static_cast<unsigned char>(b[i]));}CHECK(in.eof(),"Hash read failed");std::memcpy(out,h.result(),32);});}
TZ_API int tz_header(const char* source,unsigned char* out,int size){return guard([&]{CHECK(size>=0&&size<=256&&out,"Invalid header buffer");auto in=infile(path(source));std::memset(out,0,size);in.read(reinterpret_cast<char*>(out),size);CHECK(!in.bad(),"Header read failed");});}
TZ_API int tz_publish(const char* output,const unsigned char* header,int n,const char* payload){return guard([&]{CHECK(header&&n>=0&&n<=256,"Invalid header buffer");auto o=fs::absolute(path(output));Temp stage(o.parent_path());auto tmp=stage.p/"archive";auto out=outfile(tmp);write_bytes(out,reinterpret_cast<const char*>(header),n);auto in=infile(path(payload));copy(in,out);close(out);publish_new(tmp,o);});}
