// SPDX-License-Identifier: MIT OR Apache-2.0
// Thin native interoperability layer: standard archive and compression libraries.
// Application policy, CLI, TZIP header and codec selection are implemented in Tigr.
#include <archive.h>
#include <archive_entry.h>
#include <zstd.h>
#include "libzpaq.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <locale.h>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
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
TZ_API const char* tz_error(){return error.c_str();}
TZ_API const char* tz_result(){return result.c_str();}
TZ_API int tz_temp(){return guard([]{result=utf(scratch(fs::temp_directory_path()));});}
TZ_API int tz_cleanup(const char* p){return guard([&]{auto d=path(p);CHECK(d.filename().u8string().rfind("tigrzip-stage-",0)==0&&fs::weakly_canonical(d.parent_path())==fs::weakly_canonical(fs::temp_directory_path()),"Invalid stage");fs::remove_all(d);});}
TZ_API int64_t tz_size(const char* p){try{auto n=fs::file_size(path(p));if(n>LIMIT*2)return -1;return int64_t(n);}catch(...){return -1;}}
TZ_API int tz_pack(const char* p,int format,const char* list,const char* excluded){return guard([&]{pack(path(p),format,list,excluded?excluded:"");});}
TZ_API int tz_standard_create(const char* p,int format,const char* list){return guard([&]{auto o=fs::absolute(path(p));CHECK(!fs::exists(o),"Destination already exists");Temp t(o.parent_path());pack(t.p/"data",format,list,utf(o));publish_new(t.p/"data",o);});}
TZ_API int tz_archive_op(const char* p,int mode,const char* dest){return guard([&]{if(mode==0||mode==1)scan(path(p),nullptr,mode);else{CHECK(mode==2,"Unknown operation");auto o=fs::absolute(path(dest));CHECK(!fs::exists(o),"Extraction destination exists");Temp t(o.parent_path());auto root=t.p/"files";fs::create_directory(root);scan(path(p),&root,2);CHECK(fs::create_directory(o),"Destination exists");try{for(auto& e:fs::directory_iterator(root))fs::rename(e.path(),o/e.path().filename());}catch(...){fs::remove_all(o);throw;}}});}
TZ_API int tz_encode(int codec,const char* source,const char* output,int level){return guard([&]{auto in=infile(path(source));auto out=outfile(path(output));
    if(codec==0)copy(in,out);else if(codec==1)zstd_encode(in,out,level);else if(codec==2){ZReader r(in);ZWriter w(out,LIMIT);auto m=std::to_string(std::clamp(level,1,5));libzpaq::compress(&r,&w,m.c_str());}else throw Error("Unknown codec");close(out);});}
TZ_API int tz_decode(int codec,const char* source,int64_t offset,const char* output,int64_t expected){return guard([&]{CHECK(offset>=0&&expected>=0&&U(expected)<=LIMIT,"Invalid decode limit");auto in=infile(path(source),U(offset));auto out=outfile(path(output));if(codec==0)copy(in,out,U(expected));else if(codec==1)zstd_decode(in,out,U(expected));else if(codec==2){ZReader r(in);ZWriter w(out,U(expected));libzpaq::decompress(&r,&w);}else throw Error("Unknown codec");close(out);CHECK(fs::file_size(path(output))==U(expected),"Decoded size mismatch");});}
TZ_API int tz_hash(const char* source,unsigned char* out){return guard([&]{CHECK(out,"Null hash");auto in=infile(path(source));libzpaq::SHA256 h;std::vector<char>b(BUFFER);while(in){in.read(b.data(),b.size());auto n=in.gcount();for(std::streamsize i=0;i<n;++i)h.put(static_cast<unsigned char>(b[i]));}CHECK(in.eof(),"Hash read failed");std::memcpy(out,h.result(),32);});}
TZ_API int tz_header(const char* source,unsigned char* out,int size){return guard([&]{CHECK(size>=0&&size<=256&&out,"Invalid header buffer");auto in=infile(path(source));std::memset(out,0,size);in.read(reinterpret_cast<char*>(out),size);CHECK(!in.bad(),"Header read failed");});}
TZ_API int tz_publish(const char* output,const unsigned char* header,int n,const char* payload){return guard([&]{CHECK(header&&n>=0&&n<=256,"Invalid header buffer");auto o=fs::absolute(path(output));Temp stage(o.parent_path());auto tmp=stage.p/"archive";auto out=outfile(tmp);write_bytes(out,reinterpret_cast<const char*>(header),n);auto in=infile(path(payload));copy(in,out);close(out);publish_new(tmp,o);});}
