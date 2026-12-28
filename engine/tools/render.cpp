#include "avatar/character.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

int main(int argc,char** argv){
    if(argc<4){
        std::cerr<<"Usage: avatar_render PROJECT_ROOT Retrato|corpo_inteiro OUTPUT.png [--raw] [--project PATH]\n";
        return 2;
    }
    try{
        avatar::Mode mode;
        std::string_view name(argv[2]);
        if(name=="Retrato")mode=avatar::Mode::Portrait;
        else if(name=="corpo_inteiro")mode=avatar::Mode::WholeBody;
        else throw std::invalid_argument("unknown catalog");
        bool raw=false;
        std::filesystem::path project;
        for(int i=4;i<argc;++i){
            std::string_view arg(argv[i]);
            if(arg=="--raw")raw=true;
            else if(arg=="--project"&&i+1<argc&&project.empty())project=argv[++i];
            else throw std::invalid_argument("unknown option");
        }
        avatar::CharacterEngine engine{std::filesystem::path(argv[1])};
        if(!project.empty()){
            auto report=engine.loadProject(project);
            for(const auto& warning:report.warnings)std::cerr<<warning<<'\n';
        }
        engine.switchMode(mode);
        if(engine.selected(avatar::Category::Body)==0)throw std::runtime_error("private body artwork is missing");
        if(raw)engine.setRawPreview(true);
        engine.exportPng(std::filesystem::path(argv[3]));
        std::cout<<"Avatar exported.\n";
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
