#include "capture_console.hpp"
#include <algorithm>
#include <stb/stb_image.h>
#include <array>
#include <cerrno>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
namespace fs=std::filesystem;
using companion::Json;
namespace cli {
#if defined(__APPLE__) || defined(__linux__)
namespace {
constexpr const char *remote=R"REMOTE(set -eu
export XDG_RUNTIME_DIR=/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
if [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]; then echo 'The RG DS Plus Wayland session is unavailable.' >&2; exit 1; fi
work=$(mktemp -d /tmp/rgdsplus-screens.XXXXXX)
trap 'rm -rf -- "$work"' EXIT
grim -s 1 -o DSI-2 "$work/top.png"
grim -s 1 -o DSI-1 "$work/bottom.png"
tar -C "$work" -cf - top.png bottom.png
)REMOTE";
struct Scratch { fs::path path; ~Scratch() { std::error_code ignored; fs::remove_all(path,ignored); } };
std::string unique() { static constexpr char chars[]="abcdefghijklmnopqrstuvwxyz0123456789"; std::random_device r; std::string s; for (int i=0;i<8;++i) s+=chars[r()%36]; return s; }
std::string timestamp() { auto now=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()); std::tm t{}; localtime_r(&now,&t); std::ostringstream out; out<<std::put_time(&t,"%Y%m%d-%H%M%S"); return out.str(); }
void ssh_capture(const fs::path &ssh, const std::string &host, const fs::path &input, const fs::path &output) {
    std::vector<std::string> args={ssh.string(),"-o","BatchMode=yes","-o","ConnectTimeout=5",host,"sh","-s"};
    std::vector<char*> argv; for (auto &arg:args) argv.push_back(arg.data()); argv.push_back(nullptr);
    int output_fd=open(output.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
    if (output_fd<0) throw std::runtime_error("Cannot create SSH capture file.");
    posix_spawn_file_actions_t actions;
    if (posix_spawn_file_actions_init(&actions)) { close(output_fd); throw std::runtime_error("Cannot prepare SSH capture."); }
    int rc=posix_spawn_file_actions_addopen(&actions,STDIN_FILENO,input.c_str(),O_RDONLY,0);
    if (!rc) rc=posix_spawn_file_actions_adddup2(&actions,output_fd,STDOUT_FILENO);
    if (!rc) rc=posix_spawn_file_actions_addclose(&actions,output_fd);
    if (rc) { posix_spawn_file_actions_destroy(&actions); close(output_fd); throw std::runtime_error("Cannot prepare SSH files."); }
    pid_t pid=0; rc=posix_spawnp(&pid,argv[0],&actions,nullptr,argv.data(),environ); posix_spawn_file_actions_destroy(&actions); close(output_fd);
    if (rc) throw std::runtime_error("Cannot start SSH: " + std::to_string(rc));
    int status=0; while (waitpid(pid,&status,0)<0) if (errno!=EINTR) throw std::runtime_error("Cannot wait for SSH.");
    if (!WIFEXITED(status) || WEXITSTATUS(status)!=0) throw std::runtime_error("Console capture over SSH failed.");
}
uint64_t octal(const unsigned char *p,size_t n) {
    uint64_t value=0; bool digit=false;
    for (size_t i=0;i<n && p[i];++i) {
        if (p[i]==' ' && !digit) continue;
        if (p[i]<'0' || p[i]>'7' || value>(UINT64_MAX-7)/8) throw std::runtime_error("Invalid console archive header.");
        digit=true; value=value*8+(p[i]-'0');
    }
    return value;
}
std::string field(const unsigned char *p,size_t n) { size_t len=0; while (len<n && p[len]) ++len; return std::string(reinterpret_cast<const char*>(p),len); }
void extract_pair(const fs::path &archive,const fs::path &directory) {
    auto size=fs::file_size(archive); if (size>64U*1024*1024) throw std::runtime_error("Console capture archive is too large.");
    std::ifstream in(archive,std::ios::binary); if (!in) throw std::runtime_error("Cannot read console capture archive.");
    std::array<unsigned char,512> header{}; bool top=false,bottom=false;
    while (in.read(reinterpret_cast<char*>(header.data()),header.size())) {
        if (std::all_of(header.begin(),header.end(),[](unsigned char c){return c==0;})) break;
        uint64_t sum=0; for (size_t i=0;i<header.size();++i) sum+=(i>=148 && i<156) ? ' ' : header[i];
        if (sum!=octal(header.data()+148,8)) throw std::runtime_error("Invalid console archive checksum.");
        auto name=field(header.data(),100); auto prefix=field(header.data()+345,155);
        if (!prefix.empty() || (name!="top.png" && name!="bottom.png") || (header[156]!=0 && header[156]!='0')) throw std::runtime_error("Unexpected file in console capture archive.");
        bool &seen=name=="top.png" ? top : bottom; if (seen) throw std::runtime_error("Duplicate file in console capture archive."); seen=true;
        auto length=octal(header.data()+124,12);
        if (length>32U*1024*1024) throw std::runtime_error("Console screenshot is too large.");
        std::vector<char> data(static_cast<size_t>(length));
        if (!in.read(data.data(),static_cast<std::streamsize>(data.size()))) throw std::runtime_error("Truncated console screenshot.");
        in.ignore(static_cast<std::streamsize>((512-length%512)%512)); if (!in) throw std::runtime_error("Truncated console archive.");
        const unsigned char sig[]={137,80,78,71,13,10,26,10};
        auto *b=reinterpret_cast<const unsigned char*>(data.data());
        if (data.size()<24 || !std::equal(sig,sig+8,b) || std::string(data.data()+12,4)!="IHDR") throw std::runtime_error("Invalid console screenshot PNG.");
        auto number=[&](int i){return (uint32_t(b[i])<<24)|(uint32_t(b[i+1])<<16)|(uint32_t(b[i+2])<<8)|b[i+3];};
        if (number(16)!=1024 || number(20)!=768) throw std::runtime_error("Unexpected console screenshot dimensions; expected 1024x768.");
        int width=0,height=0,channels=0;
        auto *pixels=stbi_load_from_memory(b,static_cast<int>(data.size()),&width,&height,&channels,4);
        if (!pixels) throw std::runtime_error("Cannot decode console screenshot PNG.");
        stbi_image_free(pixels);
        if (width!=1024 || height!=768) throw std::runtime_error("Unexpected console screenshot dimensions; expected 1024x768.");
        std::ofstream file(directory/name,std::ios::binary); file.write(data.data(),static_cast<std::streamsize>(data.size())); if (!file) throw std::runtime_error("Cannot write console screenshot.");
    }
    if (!top || !bottom) throw std::runtime_error("Console archive does not contain both screenshots.");
}
}
void capture_console(const Json &settings,const fs::path &ssh,bool json) {
    auto host=settings.at("console_host").get<std::string>();
    fs::path screenshots=settings.at("screenshots").get<std::string>(); fs::create_directories(screenshots);
    Scratch scratch; std::string id;
    for (int i=0;i<100;++i) { id=unique(); scratch.path=screenshots/(".screenshot."+id); if (fs::create_directory(scratch.path)) break; scratch.path.clear(); }
    if (scratch.path.empty()) throw std::runtime_error("Cannot create screenshot workspace.");
    { std::ofstream script(scratch.path/"remote.sh"); script<<remote; if (!script) throw std::runtime_error("Cannot prepare console capture."); }
    ssh_capture(ssh,host,scratch.path/"remote.sh",scratch.path/"panels.tar");
    extract_pair(scratch.path/"panels.tar",scratch.path);
    auto prefix="screenshot-"+timestamp()+"-"+id;
    auto top=screenshots/(prefix+"-top.png"), bottom=screenshots/(prefix+"-bottom.png");
    fs::copy_file(scratch.path/"top.png",top);
    try { fs::copy_file(scratch.path/"bottom.png",bottom); } catch (...) { std::error_code ignored; fs::remove(top,ignored); throw; }
    if(json)std::cout<<Json{{"version",1},{"event","capture_complete"},{"top",top.string()},{"bottom",bottom.string()}}.dump()<<'\n';
    else std::cout<<top.string()<<'\n'<<bottom.string()<<'\n';
}
#else
void capture_console(const Json &,const fs::path &,bool) { throw std::runtime_error("Console capture is not yet available on this platform."); }
#endif
}
