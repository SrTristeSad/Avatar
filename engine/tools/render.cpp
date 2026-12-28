#include "avatar/character.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

int main(int argc,char** argv){
    if(argc!=4&&argc!=5){
        std::cerr<<"Usage: avatar_render PROJECT_ROOT Retrato|corpo_inteiro OUTPUT.png [--raw]\n";
        return 2;
    }
    try{
        avatar::Mode mode;
        std::string_view name(argv[2]);
        if(name=="Retrato")mode=avatar::Mode::Portrait;
        else if(name=="corpo_inteiro")mode=avatar::Mode::WholeBody;
        else throw std::invalid_argument("unknown catalog");
        if(argc==5&&std::string_view(argv[4])!="--raw")throw std::invalid_argument("unknown option");
        avatar::CharacterEngine engine{std::filesystem::path(argv[1])};
        engine.switchMode(mode);
        if(engine.selected(avatar::Category::Body)==0)throw std::runtime_error("private body artwork is missing");
        if(argc==5)engine.setRawPreview(true);
        engine.exportPng(std::filesystem::path(argv[3]));
        std::cout<<"Avatar exported.\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
