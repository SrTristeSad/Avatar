#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include "visual_math.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <type_traits>

namespace avatar {
namespace {
using Records=std::map<std::string,std::string>;
constexpr std::size_t maxProject=32*1024*1024;
constexpr std::size_t maxSelectionMemory=64*1024*1024;
constexpr std::size_t maxRecords=200000;
constexpr std::size_t maxPoints=12000;
constexpr std::size_t maxStrokes=600;
std::size_t mi(Mode m){return m==Mode::Portrait?0:1;}
Mode modeFrom(int i){if(i==0)return Mode::Portrait;if(i==1)return Mode::WholeBody;throw std::runtime_error("invalid mode");}
Category categoryFrom(int i){if(i<1||i>14)throw std::runtime_error("invalid category");return static_cast<Category>(i);}
Channel channelFrom(int i){if(i<0||i>3)throw std::runtime_error("invalid channel");return static_cast<Channel>(i);}
Blend blendFrom(int i){if(i<1||i>6)throw std::runtime_error("invalid blend");return static_cast<Blend>(i);}
template<class T> T number(std::string_view s){
    T v{};auto r=std::from_chars(s.data(),s.data()+s.size(),v);
    if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size())throw std::runtime_error("invalid project number");
    if constexpr(std::is_floating_point_v<T>)if(!std::isfinite(v))throw std::runtime_error("non-finite project value");
    return v;
}
bool boolean(std::string_view s){int v=number<int>(s);if(v<0||v>1)throw std::runtime_error("invalid flag");return v!=0;}
// Bound the allocation while parsing, not after collecting all tokens.
std::vector<std::string_view> split(std::string_view s,char delimiter,std::size_t limit=22){
    std::vector<std::string_view> out;
    while(true){
        if(out.size()>=limit)throw std::runtime_error("too many project fields");
        auto p=s.find(delimiter);out.push_back(s.substr(0,p));if(p==s.npos)break;s.remove_prefix(p+1);
    }
    return out;
}
constexpr char hex[]="0123456789ABCDEF";
std::string encode(std::string_view s){
    std::string out;out.reserve(s.size()*2);
    for(unsigned char c:s){out+=hex[c>>4];out+=hex[c&15];}return out;
}
unsigned digit(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='A'&&c<='F')return c-'A'+10;
    if(c>='a'&&c<='f')return c-'a'+10;
    throw std::runtime_error("invalid hexadecimal project field");
}
std::string decode(std::string_view s){
    if(s.size()%2)throw std::runtime_error("invalid hexadecimal field length");
    std::string result;result.reserve(s.size()/2);
    for(std::size_t i=0;i<s.size();i+=2)result+=static_cast<char>(digit(s[i])*16+digit(s[i+1]));
    return result;
}
std::string encodeCoverage(const std::vector<std::uint8_t>& values){
    std::string runs;bool smaller=true;
    for(std::size_t i=0;i<values.size();){
        std::size_t start=i++;while(i<values.size()&&values[i]==values[start])++i;
        auto length=static_cast<std::uint32_t>(i-start);
        for(int byte=0;byte<4;++byte)runs+=static_cast<char>((length>>(8*byte))&255);
        runs+=static_cast<char>(values[start]);
        if(runs.size()>=values.size()){smaller=false;break;}
    }
    if(smaller)return "rle,"+encode(runs);
    return "raw,"+encode({reinterpret_cast<const char*>(values.data()),values.size()});
}
std::vector<std::uint8_t> decodeCoverage(std::string_view text,std::size_t expected){
    if(!expected||expected>maxSoftSelectionPixels)throw std::runtime_error("invalid soft mask size");
    if(text.starts_with("raw,")){
        text.remove_prefix(4);if(text.size()!=expected*2)throw std::runtime_error("invalid raw mask length");
        auto bytes=decode(text);return {bytes.begin(),bytes.end()};
    }
    if(!text.starts_with("rle,"))throw std::runtime_error("invalid mask encoding");
    text.remove_prefix(4);
    if(text.size()%10||text.size()>expected*10)throw std::runtime_error("invalid encoded mask length");
    auto bytes=decode(text);std::vector<std::uint8_t> values;values.reserve(expected);
    for(std::size_t i=0;i<bytes.size();i+=5){
        std::uint32_t length=0;
        for(int byte=0;byte<4;++byte)length|=static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[i+byte]))<<(8*byte);
        if(!length||length>expected-values.size())throw std::runtime_error("invalid mask run length");
        values.insert(values.end(),length,static_cast<std::uint8_t>(bytes[i+4]));
    }
    if(values.size()!=expected)throw std::runtime_error("incomplete mask coverage");
    return values;
}
std::string fileToken(const std::filesystem::path& p){
    auto s=p.u8string();return encode({reinterpret_cast<const char*>(s.data()),s.size()});
}
Pixel pixel(std::string_view s){
    if(s.size()!=6&&s.size()!=8)throw std::runtime_error("invalid color");
    auto b=decode(s);
    return {static_cast<std::uint8_t>(b[0]),static_cast<std::uint8_t>(b[1]),static_cast<std::uint8_t>(b[2]),
            s.size()==8?static_cast<std::uint8_t>(b[3]):static_cast<std::uint8_t>(255)};
}
std::string color(Pixel p){char c[]={static_cast<char>(p.r),static_cast<char>(p.g),static_cast<char>(p.b),static_cast<char>(p.a)};return encode({c,4});}
template<class T> std::string value(T v){
    if constexpr(std::is_same_v<T,Pixel>)return color(v);
    else if constexpr(std::is_same_v<T,bool>)return v?"1":"0";
    else {std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(std::numeric_limits<float>::max_digits10)<<v;return out.str();}
}
template<class T> void readValue(T& v,std::string_view s){
    if constexpr(std::is_same_v<T,Pixel>)v=pixel(s);
    else if constexpr(std::is_same_v<T,bool>)v=boolean(s);
    else v=number<T>(s);
}
template<class State,class F> void fields(State& s,F f){
    auto& p=s.palette;auto& e=s.effects;auto& eye=s.eyes;
    f("skin",p.skin);f("hair",p.hair);f("iris",p.iris);f("brow",p.brow);
    f("primary",p.outfit.primary);f("secondary",p.outfit.secondary);f("third",p.outfit.third);
    f("accessory",p.accessory);f("blushColor",p.blushColor);f("irisRight",p.irisRight);
    f("lineColor",p.lineColor);f("background",p.background);f("hairExtra",p.hairExtra);f("hairExtra2",p.hairExtra2);
    f("clothWhite",p.clothWhite);f("shoePrimary",p.shoe.primary);f("shoeSecondary",p.shoe.secondary);
    f("shoeThird",p.shoe.third);f("shoeDetail",p.shoeDetail);f("upperPrimary",p.upper.primary);
    f("upperSecondary",p.upper.secondary);f("upperThird",p.upper.third);f("lowerPrimary",p.lower.primary);
    f("lowerSecondary",p.lower.secondary);f("lowerThird",p.lower.third);f("shadowColor",p.shadowColor);
    f("link",p.linkBrows);f("backgroundOn",s.backgroundOn);f("browFront",s.browsInFront);
    f("rawPreview",s.rawPreview);f("effectsEnabled",s.effectsEnabled);
    f("eyeStyle",eye.style);f("eyeStyleRight",eye.rightStyle);f("eyePupil",eye.pupil);
    f("eyeShine",eye.shine);f("hetero",eye.heterochromia);
    f("power",e.strength);f("cel",e.cel);f("gloss",e.gloss);f("warmth",e.warmth);
    f("cast",e.castStrength);f("volume",e.volume);f("angle",e.angle);f("elevation",e.elevation);
    f("blush",e.blush);f("spread",e.spread);f("lineMode",e.lineMode);f("lineTolerance",e.lineTolerance);
    f("lineEyes",e.lineEyes);f("lineMouth",e.lineMouth);f("freckles",e.freckles);f("seed",e.seed);
    f("freckleOpacity",e.freckleOpacity);f("freckleSize",e.freckleSize);
}
template<class T,class F> void finishFields(T& s,F f){
    f("Texture",s.textureStyle);f("Amount",s.textureAmount);f("Scale",s.textureScale);
    f("Shadow",s.shadow);f("Rim",s.rim);f("Line",s.line);
}
Finish defaultFinish(Category c){Finish f;if(c==Category::Body)f.textureAmount=.35f;return f;}
int ordinal(const Catalog& catalog,Mode m,Category c,std::string_view token){
    const auto& list=catalog.list(m,c);
    for(std::size_t i=0;i<list.size();++i)if(fileToken(list[i].filename)==token)return static_cast<int>(i+1);
    throw std::runtime_error("project references a missing asset: "+std::string(categoryDirectory(c)));
}
std::string prefix(Mode mode){return "mode."+std::to_string(mi(mode))+".";}
std::string piecePrefix(Mode mode,Category c,const std::filesystem::path& file){
    return "piece."+std::to_string(mi(mode))+"."+std::to_string(static_cast<int>(c))+"."+fileToken(file)+".";
}
void normalize(CharacterState& s){VisualContext v;v.eyes=s.eyes;v.effects=s.effects;auto n=visual::normalized(v);s.eyes=n.eyes;s.effects=n.effects;}
Finish normalize(Finish f){VisualContext v;v.finish=f;return visual::normalized(v).finish;}
Records readRecords(const std::filesystem::path& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("cannot open project");
    auto size=in.tellg();if(size<=0||size>static_cast<std::streamoff>(maxProject))throw std::runtime_error("invalid project size");
    in.seekg(0);Records r;std::string line;
    while(std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(r.empty()&&line.starts_with("\xEF\xBB\xBF"))line.erase(0,3);
        if(line.empty())continue;
        auto at=line.find('=');if(at==line.npos||at==0)throw std::runtime_error("invalid project record");
        if(r.size()>=maxRecords)throw std::runtime_error("too many project records");
        if(!r.emplace(line.substr(0,at),line.substr(at+1)).second)throw std::runtime_error("duplicate project key");
    }
    if(!in.eof())throw std::runtime_error("cannot read project");
    return r;
}
void saveRecords(const std::filesystem::path& path,const Records& records){
    if(records.size()>maxRecords)throw std::runtime_error("too many project records");
    std::ostringstream out;for(const auto& [key,v]:records)out<<key<<'='<<v<<'\n';
    auto data=out.str();if(data.size()>maxProject)throw std::runtime_error("project size limit exceeded");
    auto temp=path;temp+=".tmp-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(std::random_device{}());
    try{
        std::ofstream file(temp,std::ios::binary|std::ios::trunc);
        if(!file||!file.write(data.data(),static_cast<std::streamsize>(data.size())))throw std::runtime_error("cannot write project");
        file.close();if(!file)throw std::runtime_error("cannot close project");
        std::filesystem::rename(temp,path);
    }catch(...){std::error_code ec;std::filesystem::remove(temp,ec);throw;}
}
std::string strokeText(const Stroke& stroke,int imageId,int selectionId=0,int patchId=0){
    const auto& b=stroke.brush;
    if(stroke.surface){
        const auto& p=*stroke.surface;const auto& a=p.area;const auto& style=p.style;
        return "surface,"+value(static_cast<int>(style.mode))+","+color(style.first)+","+color(style.second)+","+value(style.opacity)+","+
            value(p.start.x)+","+value(p.start.y)+","+value(p.end.x)+","+value(p.end.y)+","+
            value(a.x0)+","+value(a.y0)+","+value(a.x1)+","+value(a.y1)+","+value(selectionId)+","+value(imageId);
    }
    if(stroke.eraseSelection)return "eraseSelection,"+value(selectionId);
    if(stroke.patch)return "patch,"+value(patchId)+","+value(stroke.patch->x)+","+value(stroke.patch->y);
    if(stroke.transform){
        const auto& t=*stroke.transform;
        auto result="transform,"+value(selectionId)+","+value(t.dx)+","+value(t.dy)+","+value(t.angle)+","+value(t.scaleX)+","+value(t.scaleY);
        if(t.sampling==TransformSampling::Bilinear)result+=",1";
        return result;
    }
    if(!stroke.fill.empty()){
        std::string s="fill,"+color(b.color)+","+value(b.flow)+","+value(b.erase);
        if(selectionId)s+=","+value(selectionId);
        for(auto run:stroke.fill)s+=";"+std::to_string(run.y)+","+std::to_string(run.x0)+","+std::to_string(run.x1);
        return s;
    }
    std::string s=color(b.color)+","+value(b.size)+","+value(b.softness)+","+value(b.flow)+","+value(b.erase)+","+value(b.usePressure);
    s+=","+value(static_cast<int>(b.tip))+","+value(b.aspect)+","+value(b.rotation)+","+value(b.spacing)
       +","+value(static_cast<int>(b.pressureCurve))+","+value(b.sizePressure)+","+value(b.flowPressure)
       +","+value(static_cast<int>(b.texture))+","+value(b.textureAmount)+","+value(b.textureSeed)+","+value(imageId);
    if(selectionId||stroke.symmetry)s+=","+value(selectionId);
    if(stroke.symmetry){const auto& g=*stroke.symmetry;s+=","+value(g.vertical)+","+value(g.horizontal)+","+value(g.axisX)+","+value(g.axisY);}
    for(auto p:stroke.points)s+=";"+value(p.x)+","+value(p.y)+","+value(p.pressure);
    return s;
}
Stroke readStroke(std::string_view s,bool legacy,Pixel legacyColor,float scale,int version=0,const std::map<int,BrushImage>* images=nullptr,const std::map<int,SelectionPtr>* selections=nullptr,const std::map<int,std::shared_ptr<const Image>>* patches=nullptr){
    if(s.starts_with("surface,")){
        if(legacy||version<11)throw std::runtime_error("unexpected surface operation");
        auto h=split(s,',');if(h.size()!=15)throw std::runtime_error("invalid surface record");
        int mode=number<int>(h[1]),mask=number<int>(h[13]),image=number<int>(h[14]);
        if(mode<0||mode>static_cast<int>(version>=12?SurfaceMode::Knit:SurfaceMode::ImagePattern)||mask<0||image<0||
           ((mode==static_cast<int>(SurfaceMode::ImagePattern))!=(image!=0)))
            throw std::runtime_error("invalid surface references");
        SurfaceStyle style{static_cast<SurfaceMode>(mode),pixel(h[2]),pixel(h[3]),number<float>(h[4])};
        Stroke result;
        if(mask){if(!selections||!selections->contains(mask))throw std::runtime_error("missing surface selection");result.selection=selections->at(mask);}
        if(image){if(!images||!images->contains(image))throw std::runtime_error("missing pattern image");style.image=images->at(image);}
        result.surface=SurfacePaint{style,{number<float>(h[5]),number<float>(h[6]),1},{number<float>(h[7]),number<float>(h[8]),1},
            {number<int>(h[9]),number<int>(h[10]),number<int>(h[11]),number<int>(h[12])}};
        return result;
    }
    if(s.starts_with("eraseSelection,")){
        if(legacy||version<9||!selections)throw std::runtime_error("unexpected selection erase");
        auto h=split(s,',');if(h.size()!=2)throw std::runtime_error("invalid selection erase");
        int id=number<int>(h[1]);if(id<=0||!selections->contains(id))throw std::runtime_error("missing erase selection");
        Stroke result;result.selection=selections->at(id);result.eraseSelection=true;return result;
    }
    if(s.starts_with("patch,")){
        if(legacy||version<8||!patches)throw std::runtime_error("unexpected raster patch");
        auto h=split(s,',');if(h.size()!=4)throw std::runtime_error("invalid raster patch header");
        int id=number<int>(h[1]);if(id<=0||!patches->contains(id))throw std::runtime_error("missing raster patch");
        Stroke result;result.patch=RasterPatch{patches->at(id),number<int>(h[2]),number<int>(h[3])};return result;
    }
    if(s.starts_with("transform,")){
        if(legacy||version<6||!selections)throw std::runtime_error("unexpected transform operation");
        auto h=split(s,',');if(h.size()!=7&&!(version>=7&&h.size()==8))throw std::runtime_error("invalid transform header");
        int id=number<int>(h[1]);if(id<=0||!selections->contains(id))throw std::runtime_error("missing transform selection");
        Stroke result;result.selection=selections->at(id);
        result.transform=SelectionTransform{number<float>(h[2]),number<float>(h[3]),number<float>(h[4]),number<float>(h[5]),number<float>(h[6])};
        if(h.size()==8){
            if(number<int>(h[7])!=1)throw std::runtime_error("invalid transform sampling");
            result.transform->sampling=TransformSampling::Bilinear;
        }
        return result;
    }
    if(s.starts_with("fill,")){
        if(legacy||version<4)throw std::runtime_error("unexpected fill operation");
        auto parts=split(s,';',maxFillSpans+1);
        if(parts.size()<2||parts.size()>maxFillSpans+1)throw std::runtime_error("invalid fill span count");
        auto h=split(parts[0],',');if(h.size()!=4&&!(version>=9&&h.size()==5))throw std::runtime_error("invalid fill header");
        Stroke result;result.brush.color=pixel(h[1]);result.brush.flow=number<float>(h[2]);
        result.brush.erase=boolean(h[3]);result.brush.usePressure=false;
        if(h.size()==5){
            int id=number<int>(h[4]);
            if(id<=0||!selections||!selections->contains(id)||!selections->at(id)->hasCoverage())throw std::runtime_error("missing soft fill selection");
            result.selection=selections->at(id);
        }
        result.fill.reserve(parts.size()-1);
        for(std::size_t i=1;i<parts.size();++i){
            auto run=split(parts[i],',');if(run.size()!=3)throw std::runtime_error("invalid fill span");
            result.fill.push_back({number<int>(run[0]),number<int>(run[1]),number<int>(run[2])});
        }
        return result;
    }
    auto parts=split(s,';',maxPoints+1);if(parts.size()<2||parts.size()>maxPoints+1)throw std::runtime_error("invalid stroke point count");
    auto head=split(parts[0],',');Stroke stroke;auto& b=stroke.brush;
    if(legacy){
        if(head.size()!=4)throw std::runtime_error("invalid legacy stroke");
        b={legacyColor,number<float>(head[0])*scale,number<float>(head[1]),number<float>(head[2]),boolean(head[3]),false};
    }else{
        if(head.size()!=(version>=3?17u:version==2?16u:6u)&&!(version>=5&&head.size()==18)&&!(version>=10&&head.size()==22))throw std::runtime_error("invalid native stroke");
        b={pixel(head[0]),number<float>(head[1]),number<float>(head[2]),number<float>(head[3]),boolean(head[4]),boolean(head[5])};
        if(version>=2){
            auto tip=number<int>(head[6]),curve=number<int>(head[10]),texture=number<int>(head[13]);
            if(tip<0||tip>(version>=3?4:2)||curve<0||curve>2||texture<0||texture>3)
                throw std::runtime_error("invalid brush option");
            b.tip=static_cast<BrushTip>(tip);b.aspect=number<float>(head[7]);
            b.rotation=number<float>(head[8]);b.spacing=number<float>(head[9]);
            b.pressureCurve=static_cast<PressureCurve>(curve);
            b.sizePressure=number<float>(head[11]);b.flowPressure=number<float>(head[12]);
            b.texture=static_cast<BrushTexture>(texture);b.textureAmount=number<float>(head[14]);
            b.textureSeed=number<std::uint32_t>(head[15]);
            if(version>=3){
                int id=number<int>(head[16]);
                if(id<0||((tip>=3)!=(id!=0)))throw std::runtime_error("invalid brush image reference");
                if(id){
                    auto it=images->find(id);
                    if(it==images->end())throw std::runtime_error("missing brush image");
                    b.image=it->second;
                }
                if(head.size()>=18){
                    int selectionId=number<int>(head[17]);
                    if(selectionId!=0||head.size()!=22){
                        if(selectionId<=0||!selections||!selections->contains(selectionId))throw std::runtime_error("missing stroke selection");
                        stroke.selection=selections->at(selectionId);
                    }
                    if(head.size()==22)stroke.symmetry=StrokeSymmetry{boolean(head[18]),boolean(head[19]),number<float>(head[20]),number<float>(head[21])};
                }
            }
        }
    }
    for(std::size_t i=1;i<parts.size();++i){
        auto p=split(parts[i],',');if(p.size()!=(legacy?2u:3u))throw std::runtime_error("invalid stroke point");
        stroke.points.push_back({number<float>(p[0])*scale,number<float>(p[1])*scale,legacy?1.f:number<float>(p[2])});
    }
    return stroke;
}
void checkPainting(Category c){
    if(c==Category::Eyes||c==Category::Brows||c==Category::Mouth||c==Category::Nose)throw std::runtime_error("invalid painting category");
}
void warn(ProjectLoadReport& report,std::string s){if(report.warnings.size()<100)report.warnings.push_back(std::move(s));}
}
// Separate user preferences; never add editor settings to avatar project records.
void EditorSession::saveBrushPreferences(const std::filesystem::path& path)const{
    Records r;auto presets=brushPresets();auto imported=presets.size();
    auto token=[&](std::size_t index){return index==imported?std::string("png"):std::string(presets[index].id);};
    r["format"]="avatar-brush-preferences-1";r["active"]=token(activePreset_);r["previous"]=token(previousPaintPreset_);
    r["color"]=value(brush_.color);
    auto encodeBrush=[&](const Brush& input,int id){
        Brush b=normalizeBrush(input);
        if(const auto* image=b.image.get()){
            static_assert(sizeof(Pixel)==4);
            std::string_view raw(reinterpret_cast<const char*>(image->data()),image->pixels().size()*sizeof(Pixel));
            r["image."+std::to_string(id)]=value(image->width())+","+value(image->height())+","+encode(raw);
        }else id=0;
        return strokeText({b,{{0,0,1}}},id);
    };
    for(std::size_t i=0;i<presets.size();++i){
        auto it=modifiedPresets_.find(i);
        if(i==activePreset_)r["preset."+token(i)]=encodeBrush(brush_,0);
        else if(it!=modifiedPresets_.end())r["preset."+token(i)]=encodeBrush(it->second,0);
    }
    if(imageDefault_){
        const Brush& currentImage=activePreset_==imported?brush_:imageBrush_.value();
        r["png.current"]=encodeBrush(currentImage,1);
        r["png.default"]=encodeBrush(*imageDefault_,2);
    }
    saveRecords(path,r);
}
void EditorSession::loadBrushPreferences(const std::filesystem::path& path){
    const auto r=readRecords(path);auto presets=brushPresets();auto imported=presets.size();
    auto required=[&](const std::string& key)->const std::string&{
        auto it=r.find(key);if(it==r.end())throw std::runtime_error("missing brush preference: "+key);return it->second;
    };
    if(required("format")!="avatar-brush-preferences-1")throw std::runtime_error("unsupported brush preferences");
    auto index=[&](std::string_view id){
        if(id=="png")return imported;
        for(std::size_t i=0;i<presets.size();++i)if(presets[i].id==id)return i;
        throw std::runtime_error("unknown brush preference preset");
    };
    auto active=index(required("active")),previous=index(required("previous"));
    auto col=pixel(required("color"));
    std::map<int,BrushImage> images;
    for(int id:{1,2}){
        auto it=r.find("image."+std::to_string(id));if(it==r.end())continue;
        auto parts=split(it->second,',');
        if(parts.size()!=3)throw std::runtime_error("invalid brush preference image");
        int w=number<int>(parts[0]),h=number<int>(parts[1]);
        if(w<1||h<1||w>BrushImage::maxDimension||h>BrushImage::maxDimension||parts[2].size()!=static_cast<std::size_t>(w)*h*8)
            throw std::runtime_error("invalid brush preference dimensions");
        auto raw=decode(parts[2]);Image img(w,h);
        for(std::size_t i=0;i<img.pixels().size();++i)
            img.data()[i]={static_cast<std::uint8_t>(raw[i*4]),static_cast<std::uint8_t>(raw[i*4+1]),
                          static_cast<std::uint8_t>(raw[i*4+2]),static_cast<std::uint8_t>(raw[i*4+3])};
        images.emplace(id,BrushImage(std::move(img)));
    }
    auto parse=[&](const std::string& data){
        auto stroke=readStroke(data,false,{},1,3,&images);
        if(stroke.points.size()!=1)throw std::runtime_error("invalid brush preference sample");
        return normalizeBrush(stroke.brush);
    };
    std::map<std::size_t,Brush> saved;
    for(std::size_t i=0;i<presets.size();++i){
        auto it=r.find("preset."+std::string(presets[i].id));if(it==r.end())continue;
        auto b=parse(it->second);
        if(b.image.get()||b.erase!=presets[i].brush.erase)throw std::runtime_error("invalid built-in brush preference");
        saved.emplace(i,std::move(b));
    }
    std::optional<Brush> currentImage,defaultImage;
    if(r.contains("png.current")||r.contains("png.default")){
        currentImage=parse(required("png.current"));defaultImage=parse(required("png.default"));
        if(!currentImage->image.get()||!defaultImage->image.get()||currentImage->erase||defaultImage->erase)
            throw std::runtime_error("invalid imported brush preference");
    }
    if((active==imported||previous==imported)&&!currentImage)throw std::runtime_error("missing imported brush preference");
    if(previous<imported&&presets[previous].brush.erase)throw std::runtime_error("invalid previous brush");
    Brush next=active==imported?*currentImage:saved.contains(active)?saved.at(active):makeBrushPreset(presets[active].id,col);
    next.color=col;
    cancelStroke();brush_=std::move(next);modifiedPresets_=std::move(saved);
    activePreset_=active;previousPaintPreset_=previous;imageBrush_=std::move(currentImage);imageDefault_=std::move(defaultImage);
}
void EditorSession::saveMaterialLibrary(const std::filesystem::path& path)const{
    auto list=materials_;validateMaterials(list);
    Records r;r["format"]="avatar-materials-1";r["count"]=value(list.size());
    std::map<const Image*,int> ids;
    for(std::size_t i=0;i<list.size();++i){
        const auto& p=list[i];int imageId=0;
        if(auto* image=p.style.image.get()){
            auto [it,inserted]=ids.try_emplace(image,static_cast<int>(ids.size()+1));imageId=it->second;
            if(inserted){
                static_assert(sizeof(Pixel)==4);
                std::string_view raw(reinterpret_cast<const char*>(image->data()),image->pixels().size()*sizeof(Pixel));
                r["image."+value(imageId)]=value(image->width())+","+value(image->height())+","+encode(raw);
            }
        }
        r["material."+value(i+1)]=encode(p.name)+","+value(static_cast<int>(p.style.mode))+","+value(p.style.first)+","+
            value(p.style.second)+","+value(p.style.opacity)+","+value(p.geometry.length)+","+value(p.geometry.angle)+","+
            value(p.geometry.precise)+","+value(imageId);
    }
    r["images"]=value(ids.size());saveRecords(path,r);
}
void EditorSession::loadMaterialLibrary(const std::filesystem::path& path){
    const auto r=readRecords(path);
    auto required=[&](const std::string& k)->const std::string&{
        auto it=r.find(k);if(it==r.end())throw std::runtime_error("missing material library field");return it->second;
    };
    if(required("format")!="avatar-materials-1")throw std::runtime_error("unsupported material library");
    int count=number<int>(required("count")),imageCount=number<int>(required("images"));
    if(count<0||count>static_cast<int>(maxCustomMaterials)||imageCount<0||imageCount>count||
       r.size()!=static_cast<std::size_t>(3+count+imageCount))throw std::runtime_error("invalid material library count");
    std::map<int,BrushImage> images;std::size_t bytes=0;
    for(int id=1;id<=imageCount;++id){
        auto fields=split(required("image."+value(id)),',');
        if(fields.size()!=3)throw std::runtime_error("invalid material PNG record");
        int w=number<int>(fields[0]),h=number<int>(fields[1]);
        if(w<1||h<1||w>BrushImage::maxDimension||h>BrushImage::maxDimension||fields[2].size()!=static_cast<std::size_t>(w)*h*8)
            throw std::runtime_error("invalid material PNG dimensions");
        bytes+=static_cast<std::size_t>(w)*h*sizeof(Pixel);
        if(bytes>maxMaterialImageBytes)throw std::length_error("material PNG memory limit");
        auto raw=decode(fields[2]);Image img(w,h);
        for(std::size_t i=0;i<img.pixels().size();++i)img.data()[i]={
            static_cast<std::uint8_t>(raw[i*4]),static_cast<std::uint8_t>(raw[i*4+1]),
            static_cast<std::uint8_t>(raw[i*4+2]),static_cast<std::uint8_t>(raw[i*4+3])};
        images.emplace(id,BrushImage(std::move(img)));
    }
    std::vector<SurfacePreset> next;next.reserve(count);std::map<int,bool> used;
    for(int i=1;i<=count;++i){
        auto h=split(required("material."+value(i)),',');if(h.size()!=9||h[0].size()>192)throw std::runtime_error("invalid material record");
        int mode=number<int>(h[1]),imageId=number<int>(h[8]);
        if(mode<0||mode>static_cast<int>(SurfaceMode::Knit)||imageId<0||
            ((mode==static_cast<int>(SurfaceMode::ImagePattern))!=(imageId!=0)))throw std::runtime_error("invalid material image reference");
        SurfaceStyle style{static_cast<SurfaceMode>(mode),pixel(h[2]),pixel(h[3]),number<float>(h[4])};
        if(imageId){
            auto found=images.find(imageId);if(found==images.end())throw std::runtime_error("missing material image");
            style.image=found->second;used[imageId]=true;
        }
        next.push_back({decode(h[0]),std::move(style),{number<float>(h[5]),number<float>(h[6]),boolean(h[7])}});
    }
    if(used.size()!=images.size())throw std::runtime_error("unused material images");
    validateMaterials(next);materials_=std::move(next);
}
void CharacterEngine::saveProject(const std::filesystem::path& destination)const{
    Records r;
    int formatVersion=3;r["activeMode"]=value(static_cast<int>(mode_));r["canvas"]=value(size_);
    for(auto mode:{Mode::Portrait,Mode::WholeBody}){
        auto s=states_[mi(mode)];normalize(s);auto p=prefix(mode);
        fields(s,[&](const char* name,const auto& v){r[p+name]=value(v);});
        for(int i=1;i<=14;++i){
            int n=s.selected[i-1];
            r[p+"part"+std::to_string(i)]=n?fileToken(catalog_.at(mode,categoryFrom(i),n).filename):"-";
        }
    }
    for(const auto& [key,f]:finishes_){
        auto p=piecePrefix(key.mode,key.category,key.filename)+"finish.";
        auto valid=normalize(f);
        finishFields(valid,[&](const char* name,auto v){r[p+name]=value(v);});
    }
    // Embed each immutable image once, shared among all referencing strokes.
    std::map<const Image*,int> imageIds;
    std::size_t embeddedBytes=0;
    auto imageId=[&](const BrushImage& brush){
        const auto* image=brush.get();if(!image)return 0;
        auto found=imageIds.find(image);if(found!=imageIds.end())return found->second;
        int id=static_cast<int>(imageIds.size()+1);
        static_assert(sizeof(Pixel)==4);
        const auto bytes=image->pixels().size()*sizeof(Pixel);
        if(embeddedBytes+bytes*2>maxProject)throw std::runtime_error("embedded brush images exceed project size limit");
        embeddedBytes+=bytes*2;
        std::string_view raw(reinterpret_cast<const char*>(image->pixels().data()),bytes);
        r["brushImage."+std::to_string(id)]=value(image->width())+","+value(image->height())+","+encode(raw);
        imageIds.emplace(image,id);return id;
    };
    std::map<const SelectionMask*,int> selectionIds;
    std::size_t selectionMemory=0;
    auto selectionId=[&](const SelectionPtr& selection){
        if(!selection)return 0;
        auto found=selectionIds.find(selection.get());if(found!=selectionIds.end())return found->second;
        int id=static_cast<int>(selectionIds.size()+1);
        auto bytes=(static_cast<std::size_t>(selection->height())+1)*sizeof(std::uint32_t)+selection->spans().size()*sizeof(FillSpan)+selection->coverageBytes();
        if(bytes>maxSelectionMemory-selectionMemory)throw std::runtime_error("embedded selection memory limit");
        selectionMemory+=bytes;
        std::string encoded=value(selection->width())+","+value(selection->height());
        for(auto run:selection->spans())encoded+=";"+std::to_string(run.y)+","+std::to_string(run.x0)+","+std::to_string(run.x1);
        if(embeddedBytes+encoded.size()>maxProject)throw std::runtime_error("embedded selections exceed project size limit");
        embeddedBytes+=encoded.size();r["selection."+std::to_string(id)]=std::move(encoded);
        if(selection->hasCoverage()){
            auto data=encodeCoverage(selection->coverages());
            if(data.size()>maxProject-embeddedBytes)throw std::runtime_error("soft selections exceed project size limit");
            embeddedBytes+=data.size();r["selectionCoverage."+std::to_string(id)]=std::move(data);
        }
        selectionIds.emplace(selection.get(),id);return id;
    };
    std::map<const Image*,int> patchIds;
    std::size_t patchMemory=0;
    auto patchId=[&](const std::optional<RasterPatch>& patch){
        if(!patch)return 0;
        const auto* image=patch->image.get();
        if(auto found=patchIds.find(image);found!=patchIds.end())return found->second;
        const auto bytes=image->pixels().size()*sizeof(Pixel);
        if(bytes>maxProjectPatchBytes-patchMemory)throw std::runtime_error("embedded raster patch memory limit");
        auto png=encodePng(*image);
        if(png.size()*2>maxProject-embeddedBytes)throw std::runtime_error("embedded raster patches exceed project size limit");
        int id=static_cast<int>(patchIds.size()+1);
        patchMemory+=bytes;embeddedBytes+=png.size()*2;
        r["patchImage."+std::to_string(id)]=value(image->width())+","+value(image->height())+","+
            encode({reinterpret_cast<const char*>(png.data()),png.size()});
        patchIds.emplace(image,id);return id;
    };
    for(const auto& [key,loaded]:loaded_){
        if(!loaded.edited)continue;
        auto p=piecePrefix(key.mode,key.category,key.filename);
        if(auto& weave=loaded.piece.weave();weave){
            auto w=*weave;r[p+"weave"]=color(w.color)+","+value(w.spacing)+","+value(w.intensity)+","+value(w.opacity)+","+value(static_cast<int>(w.blend));
        }
        for(const auto& [ch,layer]:loaded.piece.layers()){
            if(layer.strokeActive())throw std::logic_error("finish active stroke before saving");
            auto l=p+"layer."+std::to_string(static_cast<int>(ch));
            r[l]=value(static_cast<int>(layer.blend()))+","+value(layer.opacity())+","+value(layer.visible())+","+value(layer.blur());
            if(layer.tint()){formatVersion=std::max(formatVersion,13);r[l]+=","+color(*layer.tint());}
            int s=0;for(const auto& stroke:layer.strokes()){
                int requiredVersion=stroke.surface?
                     (stroke.surface->style.mode>SurfaceMode::ImagePattern||stroke.surface->end.x<0||stroke.surface->end.y<0||
                      stroke.surface->end.x>size_||stroke.surface->end.y>size_?12:11):stroke.symmetry?10:stroke.eraseSelection||(stroke.selection&&stroke.selection->hasCoverage())?9:
                    stroke.patch?8:stroke.transform&&stroke.transform->sampling==TransformSampling::Bilinear?7:
                    stroke.transform?6:stroke.selection?5:!stroke.fill.empty()?4:3;
                formatVersion=std::max(formatVersion,requiredVersion);
                r[l+".stroke."+std::to_string(++s)]=strokeText(stroke,imageId(stroke.surface?stroke.surface->style.image:stroke.brush.image),selectionId(stroke.selection),patchId(stroke.patch));
            }
        }
    }
    r["format"]="avatar-native-"+value(formatVersion);
    saveRecords(destination,r);
}
AvatarExport CharacterEngine::exportPair(const std::filesystem::path& directory,std::string_view stem){
    if(stem.empty()||stem.size()>80||stem.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=stem.npos)
        throw std::invalid_argument("invalid export name");
    if(!std::filesystem::is_directory(directory))throw std::invalid_argument("export folder does not exist");
    if(!selected(Category::Body))throw std::runtime_error("install artwork before exporting");
    AvatarExport pair;
    for(int suffix=0;suffix<10000;++suffix){
        auto name=std::string(stem)+(suffix?"_"+std::to_string(suffix):"");
        pair={directory/(name+".png"),directory/(name+".avatar")};
        if(!std::filesystem::exists(pair.png)&&!std::filesystem::exists(pair.project)){
            try{saveProject(pair.project);exportPng(pair.png);}
            catch(...){std::error_code ec;std::filesystem::remove(pair.project,ec);std::filesystem::remove(pair.png,ec);throw;}
            return pair;
        }
    }
    throw std::runtime_error("export name limit");
}
ProjectLoadReport CharacterEngine::loadProject(const std::filesystem::path& source){
    const auto r=readRecords(source);
    ProjectLoadReport report;
    CharacterEngine next(projectRoot_,size_);
    next.cacheBudget_=cacheBudget_;
    next.renderWorkers_=renderWorkers_;
    next.memoryTarget_=memoryTarget_;
    auto find=[&](const std::string& k)->const std::string*{auto it=r.find(k);return it==r.end()?nullptr:&it->second;};
    auto required=[&](const std::string& k)->const std::string&{auto v=find(k);if(!v)throw std::runtime_error("missing field: "+k);return *v;};
    if(auto format=find("format");format&&(*format=="avatar-native-1"||*format=="avatar-native-2"||*format=="avatar-native-3"||*format=="avatar-native-4"||*format=="avatar-native-5"||*format=="avatar-native-6"||*format=="avatar-native-7"||*format=="avatar-native-8"||*format=="avatar-native-9"||*format=="avatar-native-10"||*format=="avatar-native-11"||*format=="avatar-native-12"||*format=="avatar-native-13")){
        const int version=*format=="avatar-native-13"?13:*format=="avatar-native-12"?12:*format=="avatar-native-11"?11:*format=="avatar-native-10"?10:*format=="avatar-native-9"?9:*format=="avatar-native-8"?8:*format=="avatar-native-7"?7:*format=="avatar-native-6"?6:*format=="avatar-native-5"?5:*format=="avatar-native-4"?4:*format=="avatar-native-3"?3:*format=="avatar-native-2"?2:1;
        if(number<int>(required("canvas"))!=size_)throw std::runtime_error("project canvas differs");
        next.mode_=modeFrom(number<int>(required("activeMode")));
        for(auto mode:{Mode::Portrait,Mode::WholeBody}){
            auto p=prefix(mode);auto& s=next.states_[mi(mode)];
            fields(s,[&](const char* name,auto& v){readValue(v,required(p+name));});normalize(s);
            for(int i=1;i<=14;++i){auto& token=required(p+"part"+std::to_string(i));s.selected[i-1]=token=="-"?0:ordinal(next.catalog_,mode,categoryFrom(i),token);}
            if(!s.selected[0]&&!next.catalog_.list(mode,Category::Body).empty()){
                // A project saved with an empty second catalogue can be opened
                // after that catalogue has been installed.
                s.selected[0]=1;
                warn(report,"Body added to previously empty catalogue.");
            }
        }
        std::map<int,BrushImage> images;
        for(const auto& [key,v]:r){
            if(!key.starts_with("brushImage."))continue;
            if(version<3)throw std::runtime_error("unexpected brush image in old format");
            int id=number<int>(std::string_view(key).substr(11));
            auto parts=split(v,',');
            if(id<=0||parts.size()!=3)throw std::runtime_error("invalid embedded brush image");
            int w=number<int>(parts[0]),h=number<int>(parts[1]);
            if(w<1||h<1||w>BrushImage::maxDimension||h>BrushImage::maxDimension||
               parts[2].size()!=static_cast<std::size_t>(w)*h*8)
                throw std::runtime_error("invalid embedded brush dimensions");
            auto raw=decode(parts[2]);
            Image image(w,h);
            for(std::size_t i=0;i<image.pixels().size();++i){
                auto u=[&](std::size_t n){return static_cast<std::uint8_t>(raw[i*4+n]);};
                image.data()[i]={u(0),u(1),u(2),u(3)};
            }
            if(!images.emplace(id,BrushImage(std::move(image))).second)
                throw std::runtime_error("duplicate embedded brush ID");
        }
        std::map<int,SelectionPtr> selections;
        std::size_t selectionMemory=0;
        for(const auto& [key,v]:r){
            if(!key.starts_with("selection."))continue;
            if(version<5)throw std::runtime_error("unexpected selection in old format");
            int id=number<int>(std::string_view(key).substr(10));auto parts=split(v,';',maxFillSpans+1);
            if(id<=0||parts.size()<2||parts.size()>maxFillSpans+1)throw std::runtime_error("invalid embedded selection");
            auto dims=split(parts[0],',');
            if(dims.size()!=2||number<int>(dims[0])!=size_||number<int>(dims[1])!=size_)throw std::runtime_error("invalid selection canvas");
            auto bytes=(static_cast<std::size_t>(size_)+1)*sizeof(std::uint32_t)+(parts.size()-1)*sizeof(FillSpan);
            if(bytes>maxSelectionMemory-selectionMemory)throw std::runtime_error("embedded selection memory limit");
            selectionMemory+=bytes;
            std::vector<FillSpan> runs;runs.reserve(parts.size()-1);
            for(std::size_t i=1;i<parts.size();++i){
                auto run=split(parts[i],',');if(run.size()!=3)throw std::runtime_error("invalid selection span");
                runs.push_back({number<int>(run[0]),number<int>(run[1]),number<int>(run[2])});
            }
            auto selection=std::make_shared<SelectionMask>(size_,size_,std::move(runs));
            if(auto data=find("selectionCoverage."+std::to_string(id));data){
                if(version<9)throw std::runtime_error("unexpected soft selection in old format");
                auto softBytes=selection->pixelCount()+selection->spans().size()*sizeof(std::uint32_t);
                if(softBytes>maxSelectionMemory-selectionMemory)throw std::runtime_error("soft selection memory limit");
                selectionMemory+=softBytes;
                auto coverage=decodeCoverage(*data,selection->pixelCount());
                selection=std::make_shared<SelectionMask>(size_,size_,selection->spans(),std::move(coverage));
                if(!selection->hasCoverage())throw std::runtime_error("invalid soft selection coverage");
            }
            if(!selections.emplace(id,std::move(selection)).second)throw std::runtime_error("duplicate selection ID");
        }
        for(const auto& [key,v]:r)if(key.starts_with("selectionCoverage.")){
            int id=number<int>(std::string_view(key).substr(18));
            if(version<9||id<=0||!selections.contains(id)||!selections.at(id)->hasCoverage())
                throw std::runtime_error("orphan selection coverage");
        }
        std::map<int,std::shared_ptr<const Image>> patches;
        std::size_t patchMemory=0;
        for(const auto& [key,v]:r){
            if(!key.starts_with("patchImage."))continue;
            if(version<8)throw std::runtime_error("unexpected raster patch in old format");
            int id=number<int>(std::string_view(key).substr(11));
            auto fields=split(v,',');
            if(id<=0||fields.size()!=3)throw std::runtime_error("invalid raster patch record");
            int w=number<int>(fields[0]),h=number<int>(fields[1]);
            if(w<1||h<1||w>8192||h>8192||static_cast<std::size_t>(w)*h>maxPatchPixels)
                throw std::runtime_error("invalid raster patch dimensions");
            auto pixels=static_cast<std::size_t>(w)*h,bytes=pixels*sizeof(Pixel);
            if(bytes>maxProjectPatchBytes-patchMemory)throw std::runtime_error("embedded raster patch memory limit");
            auto raw=decode(fields[2]);
            auto image=decodePng({reinterpret_cast<const std::uint8_t*>(raw.data()),raw.size()},8192,pixels);
            if(image.width()!=w||image.height()!=h)throw std::runtime_error("embedded raster patch dimensions mismatch");
            if(!patches.emplace(id,std::make_shared<const Image>(std::move(image))).second)
                throw std::runtime_error("duplicate raster patch ID");
            patchMemory+=bytes;
        }
        // Parse piece records, then replay in numeric order rather than lexical order.
        struct LayerRecords{std::string header;std::map<int,std::string> strokes;};
        struct PieceRecords{Mode mode;Category cat;int ordinal;Finish finish;bool hasFinish{false};
            std::optional<Weave> weave;std::map<Channel,LayerRecords> layers;};
        std::map<Key,PieceRecords> pieces;
        for(const auto& [key,v]:r){
            if(!key.starts_with("piece."))continue;
            auto tokens=split(key,'.',8);if(tokens.size()<5)throw std::runtime_error("malformed piece key");
            auto m=modeFrom(number<int>(tokens[1]));auto c=categoryFrom(number<int>(tokens[2]));
            int id=ordinal(next.catalog_,m,c,tokens[3]);Key k{m,c,next.catalog_.at(m,c,id).filename};
            PieceRecords initial{m,c,id,defaultFinish(c),false,std::nullopt,{}};
            auto& rec=pieces.try_emplace(k,std::move(initial)).first->second;
            if(tokens[4]=="finish"&&tokens.size()==6){
                bool matched=false;finishFields(rec.finish,[&](const char* name,auto& f){if(tokens[5]==name){readValue(f,v);matched=true;}});
                if(!matched)throw std::runtime_error("unknown finish field");
                rec.hasFinish=true;
            }else if(tokens[4]=="weave"&&tokens.size()==5){
                auto t=split(v,',');if(t.size()!=5)throw std::runtime_error("invalid weave");
                rec.weave=Weave{pixel(t[0]),number<float>(t[1]),number<float>(t[2]),number<float>(t[3]),blendFrom(number<int>(t[4]))};
            }else if(tokens[4]=="layer"&&(tokens.size()==6||tokens.size()==8)){
                auto& layer=rec.layers[channelFrom(number<int>(tokens[5]))];
                if(tokens.size()==6)layer.header=v;
                else{int n=number<int>(tokens[7]);if(tokens[6]!="stroke"||n<1||n>static_cast<int>(maxStrokes))throw std::runtime_error("invalid stroke index");layer.strokes.emplace(n,v);}
            }else throw std::runtime_error("unknown piece record");
        }
        for(auto& [key,rec]:pieces){
            if(rec.hasFinish)next.finishes_[key]=normalize(rec.finish);
            if(!rec.weave&&rec.layers.empty())continue;
            checkPainting(rec.cat);
            auto& l=next.loadEditable(rec.mode,rec.cat,rec.ordinal);
            if(rec.weave)l.piece.setWeave(*rec.weave);
            for(auto& [ch,records]:rec.layers){
                auto h=split(records.header,',');if(h.size()!=4&&!(version>=13&&h.size()==5))throw std::runtime_error("missing layer header");
                auto& layer=l.piece.layer(ch);
                layer.setBlend(blendFrom(number<int>(h[0])));layer.setOpacity(number<float>(h[1]));
                layer.setVisible(boolean(h[2]));layer.setBlur(number<float>(h[3]));
                if(h.size()==5)layer.setTint(pixel(h[4]));
                int expected=1;
                for(const auto& [n,text]:records.strokes){
                    if(n!=expected++)throw std::runtime_error("missing stroke index");
                    auto stroke=readStroke(text,false,{},1,version,&images,&selections,&patches);
                    if(version<12&&stroke.surface&&(stroke.surface->end.x<0||stroke.surface->end.y<0||stroke.surface->end.x>size_||stroke.surface->end.y>size_))
                        throw std::runtime_error("surface axis outside legacy canvas");
                    layer.paint(std::move(stroke));
                }
            }
        }
    }else{
        if(auto f=find("format");f&&f->starts_with("avatar-native"))throw std::runtime_error("unsupported native project version");
        report.legacy=true;
        auto m=find("mode");
        if(m&&*m!="Retrato"&&*m!="corpo_inteiro")throw std::runtime_error("unknown legacy mode");
        next.mode_=m&&*m=="corpo_inteiro"?Mode::WholeBody:Mode::Portrait;
        auto mode=next.mode_;auto& s=next.current();
        if(next.catalog_.list(mode,Category::Body).empty())
            throw std::runtime_error("Select the original artwork catalogue before importing this TXT project");
        bool recognized=false;
        fields(s,[&](const char* name,auto& v){if(auto text=find(name)){readValue(v,*text);recognized=true;}});
        if(!find("eyeStyleRight"))s.eyes.rightStyle=s.eyes.style;
        if(!m){if(s.eyes.style>=14)s.eyes.style+=8;if(s.eyes.rightStyle>=14)s.eyes.rightStyle+=8;}
        s.rawPreview=false;normalize(s);
        for(int i=1;i<=14;++i)if(auto text=find("part"+std::to_string(i))){
            recognized=true;int n=number<int>(*text);auto count=static_cast<int>(next.catalog_.list(mode,categoryFrom(i)).size());
            if(n<0||n>count)warn(report,"Legacy selection adjusted: part"+std::to_string(i));
            s.selected[i-1]=std::clamp(n,0,count);
        }
        if(!recognized)throw std::runtime_error("file is not a recognized Avatar project");
        if(!find("part3")&&s.selected[1]>0)s.selected[2]=std::min(s.selected[1],static_cast<int>(next.catalog_.list(mode,Category::FrontHair).size()));
        if(!s.selected[0]&&!next.catalog_.list(mode,Category::Body).empty())s.selected[0]=1;
        constexpr const char* groups[]={"skin","hair","hair","hair","eyes","brows","mouth","nose","cloth","upper","lower","accessory","socks","shoe"};
        for(int i=1;i<=14;++i){
            auto c=categoryFrom(i);const auto& assets=next.catalog_.list(mode,c);
            for(std::size_t j=0;j<assets.size();++j){
                auto f=defaultFinish(c);bool found=false;
                finishFields(f,[&](const char* suffix,auto& value){
                    if(auto t=find("tex"+std::to_string(i)+"p"+std::to_string(j+1)+suffix)){readValue(value,*t);found=true;}
                    else if(auto t=find(std::string(groups[i-1])+suffix)){readValue(value,*t);found=true;}
                    else if(std::string_view(suffix)=="Scale")if(auto t=find("textureScale")){readValue(value,*t);found=true;}
                });
                if(found)next.finishes_[Key{mode,c,assets[j].filename}]=normalize(f);
            }
        }
        struct OldLayer{std::optional<std::string> header;std::map<int,std::string> strokes;};
        std::map<std::tuple<int,int,int>,OldLayer> old;
        for(const auto& [key,text]:r){
            if(!key.starts_with("paint"))continue;
            auto p=key.find('p',5),c=key.find('c',p==key.npos?5:p+1),st=key.find('s',c==key.npos?5:c+1);
            if(p==key.npos||c==key.npos)continue;
            int cat=number<int>(std::string_view(key).substr(5,p-5)),id=number<int>(std::string_view(key).substr(p+1,c-p-1));
            int channel=number<int>(std::string_view(key).substr(c+1,st==key.npos?key.npos:st-c-1));
            if(cat<1||cat>14||id<1||(channel!=1&&channel!=2)||(cat>=5&&cat<=8)){warn(report,"Unsupported legacy paint key: "+key);continue;}
            auto& l=old[{cat,id,channel}];
            if(st==key.npos)l.header=text;
            else{int n=number<int>(std::string_view(key).substr(st+1));if(n<1||n>static_cast<int>(maxStrokes))throw std::runtime_error("invalid legacy stroke index");l.strokes[n]=text;}
        }
        std::size_t points=0,strokes=0;
        for(const auto& [key,rec]:old){
            auto [cat,id,ch]=key;auto c=categoryFrom(cat);
            if(static_cast<std::size_t>(id)>next.catalog_.list(mode,c).size()){warn(report,"Legacy painted asset missing: "+std::to_string(cat)+"/"+std::to_string(id));continue;}
            Pixel col=ch==1?pixel("B997C6"):pixel("FFF1CC");Blend blend=ch==1?Blend::Multiply:Blend::Screen;float opacity=.75f,blur=.15f;
            if(rec.header){auto h=split(*rec.header,',');if(h.size()!=4)throw std::runtime_error("invalid legacy layer header");col=pixel(h[0]);blend=blendFrom(number<int>(h[1]));opacity=number<float>(h[2]);blur=number<float>(h[3]);}
            auto& loaded=next.loadEditable(mode,c,id);
            auto& layer=loaded.piece.layer(ch==1?Channel::Shadow:Channel::Light);
            layer.setBlend(blend);layer.setOpacity(opacity);layer.setBlur(blur);layer.setTint(col);
            for(const auto& [n,text]:rec.strokes){
                (void)n;auto stroke=readStroke(text,true,col,size_/2000.f);
                points+=stroke.points.size();if(++strokes>maxStrokes||points>maxPoints)throw std::runtime_error("legacy painting exceeds limits");
                layer.paint(std::move(stroke));
            }
        }
        warn(report,"Legacy TXT imported: old mask strokes are replayed at native resolution; appearance may differ slightly.");
    }
    // Validate every referenced selected original, even pieces without paint.
    // Validate the inactive catalogue first and reclaim its unedited images.
    auto inactive=next.mode_==Mode::Portrait?Mode::WholeBody:Mode::Portrait;
    next.validateSelection(inactive,next.states_[mi(inactive)]);
    next.prune();
    next.validateSelection(next.mode_,next.current());
    next.prune();
    next.trimMemory();
    *this=std::move(next);
    return report;
}
}
