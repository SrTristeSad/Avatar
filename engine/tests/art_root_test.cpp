#include "../desktop/art_root.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
namespace fs=std::filesystem;
using namespace avatar;
void check(bool condition,const char* why){if(!condition)throw std::runtime_error(why);}
struct Temp{
    fs::path path=fs::temp_directory_path()/("avatar-root-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temp(){std::error_code ec;fs::remove_all(path,ec);}
};
void fixture(const fs::path& root,const char* mode){
    auto dir=root/"assets"/mode/"corpos";
    fs::create_directories(dir);
    std::ofstream(dir/"body.PnG")<<"presence-only fixture";
}
int main(int argc,char** argv){
    Temp tmp;fs::create_directories(tmp.path);
    check(discoverArtRoot(tmp.path).empty(),"empty root accepted");
    auto nested=tmp.path/"portable-art";
    fixture(nested,"corpo_inteiro");
    check(discoverArtRoot(tmp.path)==nested,"nested whole-body art not detected");
    fixture(tmp.path/"second","Retrato");
    check(discoverArtRoot(tmp.path).empty(),"ambiguous roots selected");
    fixture(tmp.path,"Retrato");
    check(discoverArtRoot(tmp.path)==tmp.path,"adjacent assets do not take precedence");
    if(argc>1)check(discoverArtRoot(fs::path(argv[1]))==fs::path(argv[1]),"private catalog not detected");
    std::cout<<"Automatic art discovery: empty, mixed-case PNG, nested, ambiguity and direct-root priority passed\n";
}
