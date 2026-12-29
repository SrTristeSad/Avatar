#include "avatar/editor.hpp"
#include "avatar/png.hpp"
#include "art_root.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <limits>
#include <iomanip>
#include <sstream>
#include <locale>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace avatar;
constexpr int panelWidth=332,catalogWidth=318,gallerySize=12,toolbarHeight=52,statusHeight=30,panelHeaderHeight=40;
constexpr COLORREF background=RGB(29,32,36),panel=RGB(40,44,49),foreground=RGB(230,233,237);
constexpr wchar_t windowClass[]=L"AvatarStudioNativeMain",canvasClass[]=L"AvatarStudioNativeCanvas",panelClass[]=L"AvatarStudioNativePanel";
enum Id:int {Root=100,Open,Save,Export,ModeBox,Background,TabParts,TabEffects,TabPaint,TabEyes,
    CategoryBox,AssetBox,Color1,Color2,Color3,Random,RandomColor,Raw,EffectsEnabled,
    Strength,Cel,Gloss,Cast,Angle,Volume,Blush,TextureStyle,TextureAmount,
    PaintTarget,ChannelBox,PresetBox,BrushColor,BrushSize,BrushFlow,LayerOpacity,Undo,Redo,Stamp,Quality,
    ResetView,GalleryPrev,GalleryNext,GalleryPage,Gallery0,Gallery1,Gallery2,Gallery3,Gallery4,Gallery5,Gallery6,Gallery7,Gallery8,Gallery9,Gallery10,Gallery11,
    BrushSoftness,BrushRotation,LayerBlend,Pressure,
    EyeShapeBox,EyeSideBox,EyeHetero,EyeColor,EyePupil,EyeShine,EyeReset,
    Shape0,Shape1,Shape2,Shape3,Shape4,
    IrisPrev,IrisNext,IrisPage,Iris0,Iris1,Iris2,Iris3,Iris4,Iris5,Iris6,Iris7,
    EffectGroup,Elevation,Warmth,ShadowColor,BlushColor,Spread,Freckles,FreckleOpacity,FreckleSize,FreckleSeed,
    TextureTarget,EffectTargetBox,TextureScale,FinishShadow,FinishRim,FinishLine,LineMode,LineTolerance,LineEyes,LineMouth,LineColor,
    PaintCategoryBox,PaintPanel,BrushPreviewBox,BrushReset,QuickEraser,ImportMode,
    BrushSpacing,BrushAspect,PressureCurveBox,SizePressure,FlowPressure,BrushTextureBox,BrushTextureAmount,
    LayerBlur,LayerVisible,AdaptivePreview,SaveBrushPrefs,LoadBrushPrefs,PaintToolBox,FillColor,FillTolerance,FillOpacity,FillContiguous,FillErase,SelectionModeBox,SelectionTolerance,SelectionContiguous,SelectAllBtn,InvertSelectionBtn,ClearSelectionBtn,SelectionInfo,TransformAngle,TransformScaleX,TransformScaleY,TransformApply,TransformReset,TransformInfo,TransformSamplingBox,CancelTransform,RefinePanelBtn,RefineRadius,RefineRadiusInfo,SelectGrow,SelectShrink,SelectSmooth,CopyPaint,PastePaint,ClipboardInfo,AlphaPanelBtn,SelectAlpha,FeatherRadius,FeatherRadiusInfo,SelectFeather,CutPaint,DeletePaint,GuideModeBox,GuideGrid,GuideStabilize,GuideVertical,GuideHorizontal,GuideAxisX,GuideAxisY,GuideVisible,GuideReset,SurfaceModeBox,SurfacePreviewBox,SurfaceColor1,SurfaceColor2,SurfaceAlpha1,SurfaceAlpha2,SurfaceOpacity,SurfaceImport,SurfaceSwap,SurfaceEdit,SurfaceApply,SurfaceCancel,SurfaceInstruction,MaterialPresetBox,MaterialName,MaterialSave,MaterialRemove,MaterialPreviewBox,MaterialPrecise,MaterialLength,MaterialAngle,MaterialSet,MaterialImport,MaterialExport,MaterialEdit,MaterialApply,MaterialCancel,MaterialInfo,
    TabColors,PaletteFieldBox,PaletteHex,PaletteSet,PalettePicker,PaletteSwatches,BrowLink,BrowFront,
    ResetAvatar,ResetAllEffects,LightPresetBox,ClearTextures,ClearLayer,LayerTint,LayerTintRemove,
    RestoreExport,OpenExportFolder,ChooseExportFolder,BrushHex,BrushHexSet,EyeLine,EyeSuggested,LayerTintHex,LayerTintHexSet,LayerTintSwatches,
    CatalogList,CatalogTitle,PiecePrev,PieceNext,PieceNone,PieceHeading,PieceFinish,PiecePaint,PieceColors,PieceEyes,
    ColorGroup0,ColorGroup1,ColorGroup2,ColorGroup3,ColorGroup4,
    ColorCard0=1000,ColorCardLast=ColorCard0+paletteFieldCount-1,
    Swatch0=1100,SwatchLast=Swatch0+17,EffectCard0=1200,EffectCardLast=EffectCard0+3,ColorHue,ColorSaturation,ColorValue,IrisGroup0=1250,IrisGroupLast=IrisGroup0+4};
constexpr std::array<const wchar_t*,14> categoryNames={L"Corpo",L"Cabelo de trás",L"Cabelo da frente",
    L"Cabelo completo",L"Olhos",L"Sobrancelhas",L"Boca",L"Nariz",L"Roupa completa",
    L"Roupa superior",L"Roupa inferior",L"Acessórios",L"Meias",L"Calçados"};
std::wstring wide(std::string_view value){
    if(value.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),nullptr,0);
    if(n<=0)return L"Erro desconhecido";
    std::wstring out(static_cast<std::size_t>(n),L' ');
    MultiByteToWideChar(CP_UTF8,0,value.data(),static_cast<int>(value.size()),out.data(),n);
    return out;
}
std::string utf8(std::wstring_view value){
    if(value.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)throw std::invalid_argument("invalid material name");
    std::string out(static_cast<std::size_t>(n),' ');
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),out.data(),n,nullptr,nullptr);
    return out;
}
std::wstring decimal(float value){
    std::wostringstream out;out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(2)<<value;return out.str();
}
float parseDecimal(std::wstring text){
    std::replace(text.begin(),text.end(),L',',L'.');
    std::wistringstream in(text);in.imbue(std::locale::classic());float result{};
    if(!(in>>result)||!std::isfinite(result))throw std::invalid_argument("invalid numeric value");
    in>>std::ws;if(!in.eof())throw std::invalid_argument("invalid numeric value");
    return result;
}
std::wstring hex(Pixel p){
    constexpr wchar_t digits[]=L"0123456789ABCDEF";
    std::wstring s=L"#";
    for(auto c:{p.r,p.g,p.b}){s+=digits[c>>4];s+=digits[c&15];}
    return s;
}
std::filesystem::path dialogFile(HWND owner,bool save,const wchar_t* filters,const wchar_t* ext){
    std::array<wchar_t,32768> name{};
    OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=owner;of.lpstrFile=name.data();
    of.nMaxFile=static_cast<DWORD>(name.size());of.lpstrFilter=filters;of.lpstrDefExt=ext;
    of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (save?GetSaveFileNameW(&of):GetOpenFileNameW(&of))?std::filesystem::path(name.data()):std::filesystem::path{};
}
std::filesystem::path chooseRoot(HWND owner,const wchar_t* title=L"Selecione a pasta do Avatar (contendo assets)"){
    BROWSEINFOW bi{};bi.hwndOwner=owner;bi.lpszTitle=title;
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE|BIF_EDITBOX;
    auto item=SHBrowseForFolderW(&bi);if(!item)return {};
    wchar_t path[MAX_PATH]{};bool ok=SHGetPathFromIDListW(item,path)!=FALSE;CoTaskMemFree(item);
    return ok?std::filesystem::path(path):std::filesystem::path{};
}
bool colorDialog(HWND owner,Pixel& color){
    static COLORREF custom[16]{};
    CHOOSECOLORW cc{};cc.lStructSize=sizeof(cc);cc.hwndOwner=owner;cc.lpCustColors=custom;
    cc.rgbResult=RGB(color.r,color.g,color.b);cc.Flags=CC_RGBINIT|CC_FULLOPEN;
    if(!ChooseColorW(&cc))return false;
    color={GetRValue(cc.rgbResult),GetGValue(cc.rgbResult),GetBValue(cc.rgbResult),color.a};return true;
}
void drawImage(HDC dc,const Image& image,RECT dest,bool lightChecker=false){
    std::vector<std::uint32_t> data(image.pixels().size());
    for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x){
        auto p=image.at(x,y);unsigned bg=(x/8+y/8)%2?(lightChecker?214:73):(lightChecker?173:53);
        auto blend=[&](unsigned c){return (c*p.a+bg*(255-p.a)+127)/255;};
        data[static_cast<std::size_t>(y)*image.width()+x]=blend(p.b)|(blend(p.g)<<8)|(blend(p.r)<<16);
    }
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width();
    info.bmiHeader.biHeight=-image.height();info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    SetStretchBltMode(dc,COLORONCOLOR);
    StretchDIBits(dc,dest.left,dest.top,dest.right-dest.left,dest.bottom-dest.top,0,0,image.width(),image.height(),data.data(),&info,DIB_RGB_COLORS,SRCCOPY);
}
struct Hsv{float hue{},saturation{},value{};};
Hsv toHsv(Pixel p){
    float r=p.r/255.f,g=p.g/255.f,b=p.b/255.f;
    float hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo,h=0;
    if(d>0){if(hi==r)h=std::fmod((g-b)/d,6.f);else if(hi==g)h=(b-r)/d+2;else h=(r-g)/d+4;}
    return {h<0?(h+6)*60:h*60,hi>0?d/hi:0,hi};
}
Pixel fromHsv(Hsv h){
    float c=h.value*h.saturation,x=c*(1-std::abs(std::fmod(h.hue/60.f,2.f)-1)),m=h.value-c;
    float r=0,g=0,b=0;
    switch(static_cast<int>(h.hue/60)%6){
        case 0:r=c;g=x;break;case 1:r=x;g=c;break;case 2:g=c;b=x;break;
        case 3:g=x;b=c;break;case 4:r=x;b=c;break;case 5:r=c;b=x;break;
    }
    auto byte=[m](float f){return static_cast<std::uint8_t>(std::clamp(std::lround((f+m)*255),0L,255L));};
    return {byte(r),byte(g),byte(b),255};
}
struct Widget{HWND hwnd{};int id{},group{},x{},y{},w{},h{},visibleH{};};
std::filesystem::path normalizedArtRoot(std::filesystem::path dir){
    dir=dir.lexically_normal();
    if(dir.has_relative_path()&&dir.filename().empty())dir=dir.parent_path();
    std::error_code ec;
    if(std::filesystem::is_directory(dir/"assets",ec))return dir;
    if(std::filesystem::is_directory(dir/modeDirectory(Mode::Portrait),ec)||
       std::filesystem::is_directory(dir/modeDirectory(Mode::WholeBody),ec)){
        // Accept selecting the assets directory itself, as well as its parent.
        if(std::filesystem::equivalent(dir,dir.parent_path()/L"assets",ec))return dir.parent_path();
    }
    return dir;
}
std::filesystem::path defaultArtRoot(){
    std::wstring module(32768,L'\0');
    auto length=GetModuleFileNameW(nullptr,module.data(),static_cast<DWORD>(module.size()));
    if(length>0&&length<module.size()){
        module.resize(length);
        auto dir=std::filesystem::path(module).parent_path();
        std::error_code ec;
        if(auto found=discoverArtRoot(dir);!found.empty())return found;
        auto current=std::filesystem::current_path(ec);
        if(!ec&&current!=dir&&hasArtRoot(current))return current;
        return dir;
    }
    return std::filesystem::current_path();
}
// Never hand a file or shell namespace string to the directory-open command.
std::filesystem::path checkedExportDirectory(const std::filesystem::path& path){
    std::error_code ec;
    auto dir=std::filesystem::canonical(path,ec);
    if(ec||!std::filesystem::is_directory(dir,ec)||ec)
        throw std::runtime_error("export directory does not exist");
    return dir;
}
struct App{
    HINSTANCE instance{};HWND window{},canvas{},status{},panelHost{},catalogHost{};HFONT font{};
    int scrollY{},scrollLimit{},scrollPage{},scrollContext{-1},wheelRemainder{};
    HBRUSH bgBrush{},panelBrush{};std::unique_ptr<EditorSession> session;
    std::vector<Widget> widgets;std::vector<std::uint32_t> pixels;
    SelectionTransform transformSettings{0,0,0,1,1,TransformSampling::Bilinear};
    SelectionPtr transformSelectionToken;
    int refineRadius{4},featherRadius{4};
    int frameSize{},tab{},previewSize{500},paintPanel{};bool pending{},closing{},adaptivePreview{true};
    std::optional<Image> brushPreviewImage,surfacePreviewImage;
    CanvasViewport view;std::array<CanvasViewport,2> modeViews;
    std::optional<POINT> brushCursor;
    bool panning{},panWithLeft{};int panX{},panY{};UINT32 activePen{};
    int galleryPage{};std::array<std::optional<Image>,gallerySize> thumbs;
    std::vector<Pixel> palettePresets;
    int irisPage{},effectGroup{},irisGroup{};
    EyeSide eyeSide{EyeSide::Left};
    std::array<std::optional<Image>,5> shapeThumbs;
    std::array<std::optional<Image>,8> irisThumbs;
    std::filesystem::path root,project,brushPrefsPath,materialPrefsPath,exportFolder,lastExport,exportPrefsPath;
    bool useLocalPrefs{true};
    std::string testError;
    static std::filesystem::path readPath(const std::filesystem::path& path){
        std::ifstream in(path,std::ios::binary);if(!in)return {};
        std::array<char,32770> buffer{};
        in.getline(buffer.data(),static_cast<std::streamsize>(buffer.size()));
        if(in.bad()||(in.fail()&&!in.eof()))return {};
        auto count=static_cast<std::size_t>(in.gcount());
        if(!in.eof()&&count) --count; // getline counts the delimiter.
        std::string value(buffer.data(),count);
        if(!value.empty()&&value.back()=='\r')value.pop_back();
        if(value.starts_with("\xef\xbb\xbf"))value.erase(0,3);
        if(value.empty()||value.size()>32768||value.find('\0')!=std::string::npos)return {};
        int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),nullptr,0);
        if(len<=0)return {};
        std::wstring decoded(static_cast<std::size_t>(len),L'\0');
        if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),static_cast<int>(value.size()),decoded.data(),len)!=len)return {};
        return std::filesystem::path(decoded);
    }
    static void writePath(const std::filesystem::path& path,const std::filesystem::path& value){
        if(path.empty())return;
        std::filesystem::create_directories(path.parent_path());
        auto text=value.u8string();
        auto tmp=path;tmp+=L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
        try{
            std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
            if(!out.write(reinterpret_cast<const char*>(text.data()),static_cast<std::streamsize>(text.size())))throw std::runtime_error("cannot save path preferences");
            out.close();if(!out)throw std::runtime_error("cannot close path preferences");
            if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("cannot replace path preferences");
        }catch(...){std::error_code ec;std::filesystem::remove(tmp,ec);throw;}
    }
    void loadExportPrefs(){
        exportFolder=root;
        if(!useLocalPrefs||exportPrefsPath.empty())return;
        wchar_t roaming[MAX_PATH]{};
        std::filesystem::path legacy;
        if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,roaming)))legacy=std::filesystem::path(roaming)/L"LOVE"/L"AvatarStudio";
        auto dir=readPath(exportPrefsPath/"native-export-folder.txt");
        if(dir.empty()&&!legacy.empty())dir=readPath(legacy/"export-folder.txt");
        std::error_code ec;
        if(!dir.empty()&&std::filesystem::is_directory(dir,ec))exportFolder=dir;
        lastExport=readPath(exportPrefsPath/"native-last-export.txt");
        if(lastExport.empty()&&!legacy.empty())lastExport=readPath(legacy/"last-export.txt");
        if(!lastExport.empty()&&!std::filesystem::is_regular_file(lastExport,ec))lastExport.clear();
        if(lastExport.empty()&&!legacy.empty()&&std::filesystem::is_regular_file(legacy/"ultimo.txt",ec))lastExport=legacy/"ultimo.txt";
    }
    void saveExportPrefs(){
        if(!useLocalPrefs||exportPrefsPath.empty())return;
        writePath(exportPrefsPath/"native-export-folder.txt",exportFolder);
        if(!lastExport.empty())writePath(exportPrefsPath/"native-last-export.txt",lastExport);
    }
    static constexpr std::array<const wchar_t*,paletteFieldCount> paletteNames={
        L"Pele",L"Cabelo",L"Íris esquerda",L"Sobrancelha",L"Roupa 1",L"Roupa 2",L"Roupa 3",L"Acessório",L"Rubor",L"Íris direita",
        L"Contorno",L"Fundo",L"Enfeite de cabelo 2",L"Enfeite de cabelo 3",L"Branco da roupa",L"Calçado 1",L"Calçado 2",L"Calçado 3",
        L"Detalhe / tênis 3",L"Superior 1",L"Superior 2",L"Superior 3",L"Inferior 1",L"Inferior 2",L"Inferior 3",L"Sombra"};
    PaletteField currentPaletteField()const{
        return static_cast<PaletteField>(std::max(0,selected(PaletteFieldBox)));
    }
    void syncPalette(){
        const auto field=currentPaletteField();auto& state=session->engine().state();
        const auto color=paletteColor(state.palette,field);
        setText(PaletteHex,hex(color));
        const auto hsv=toHsv(color);
        slide(ColorHue,static_cast<int>(std::lround(hsv.hue)));
        slide(ColorSaturation,static_cast<int>(std::lround(hsv.saturation*100)));
        slide(ColorValue,static_cast<int>(std::lround(hsv.value*100)));
        check(BrowLink,state.palette.linkBrows);check(BrowFront,state.browsInFront);
        SendMessageW(control(PaletteSwatches),CB_RESETCONTENT,0,0);
        item(PaletteSwatches,field==PaletteField::Skin?L"Tons de pele (18)":L"Cores prontas");
        if(field==PaletteField::Skin){for(auto p:skinTones())item(PaletteSwatches,hex(p).c_str());}
        else if(field==PaletteField::Iris||field==PaletteField::IrisRight){
            for(auto t:{L"#7B4D38",L"#A96E39",L"#78B5C7",L"#68AA83",L"#9669CB",L"#CE445B",L"#C8C9D9",L"#283248"})item(PaletteSwatches,t);
        }else if(field==PaletteField::Shadow){
            for(auto t:{L"#B0A0C6",L"#9CAAC6",L"#BA959F",L"#C4AC91",L"#9B9BAC",L"#BDADC0"})item(PaletteSwatches,t);
        }else if(field==PaletteField::Line){
            for(auto t:{L"#16141C",L"#352333",L"#70343F",L"#533F78",L"#26445C",L"#176A50",L"#E5C9AF",L"#FFFFFF"})item(PaletteSwatches,t);
        }else for(auto t:{L"#F2C6A8",L"#A66D4D",L"#654335",L"#EAC6D7",L"#BBA2D8",L"#609AB0",L"#FFFFFF",L"#222222"})item(PaletteSwatches,t);
        choose(PaletteSwatches,0);
        palettePresets.clear();
        const int count=static_cast<int>(SendMessageW(control(PaletteSwatches),CB_GETCOUNT,0,0));
        for(int i=1;i<count;++i){
            wchar_t value[32]{};SendMessageW(control(PaletteSwatches),CB_GETLBTEXT,i,reinterpret_cast<LPARAM>(value));
            palettePresets.push_back(parseHexColor(utf8(value)));
        }
        for(int i=ColorCard0;i<=ColorCardLast;++i)InvalidateRect(control(i),nullptr,TRUE);
        for(int i=Swatch0;i<=SwatchLast;++i)InvalidateRect(control(i),nullptr,TRUE);
        if(tab==4&&panelHost)layoutPanel();
    }
    void syncTextureLabels(){
        auto c=session->category();bool face=c==Category::Eyes||c==Category::Brows||c==Category::Mouth||c==Category::Nose;
        bool hair=c==Category::BackHair||c==Category::FrontHair||c==Category::CompleteHair;
        SendMessageW(control(TextureStyle),CB_RESETCONTENT,0,0);
        item(TextureStyle,L"Lisa");
        if(c==Category::Body){for(auto t:{L"Grão fino",L"Poros suaves",L"Papel"})item(TextureStyle,t);}
        else if(hair){for(auto t:{L"Fios desenhados",L"Mechas curvas",L"Brilho estilizado"})item(TextureStyle,t);}
        else if(!face){for(auto t:{L"Trama",L"Jeans",L"Malha",L"Cetim",L"Linho",L"Listras"})item(TextureStyle,t);}
    }
    void enableEffects(){session->engine().setEffectsEnabled(true);session->engine().setRawPreview(false);check(EffectsEnabled,true);check(Raw,false);}
    void buildMenu(){
        HMENU menu=CreateMenu(),file=CreatePopupMenu(),edit=CreatePopupMenu();
        if(!menu||!file||!edit)throw std::runtime_error("cannot create menus");
        AppendMenuW(file,MF_STRING,Open,L"Abrir projeto...");
        AppendMenuW(file,MF_STRING,Save,L"Salvar projeto");
        AppendMenuW(file,MF_STRING,Export,L"Exportar PNG + projeto");
        AppendMenuW(file,MF_SEPARATOR,0,nullptr);
        AppendMenuW(file,MF_STRING,ChooseExportFolder,L"Definir pasta de saída...");
        AppendMenuW(file,MF_STRING,OpenExportFolder,L"Abrir pasta de saída");
        AppendMenuW(file,MF_STRING,RestoreExport,L"Restaurar última exportação");
        AppendMenuW(edit,MF_STRING,ResetAvatar,L"Reiniciar avatar");
        AppendMenuW(edit,MF_STRING,ResetAllEffects,L"Restaurar efeitos e pinturas");
        AppendMenuW(edit,MF_STRING,ClearTextures,L"Remover texturas automáticas");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(file),L"Arquivo");
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(edit),L"Avatar");
        SetMenu(window,menu);
    }
    bool autoBrushPrefs{true},autoMaterialPrefs{true};
    void loadLocalBrushPrefs(){
        try{if(!brushPrefsPath.empty()&&std::filesystem::exists(brushPrefsPath))session->loadBrushPreferences(brushPrefsPath);}
        catch(const std::exception& e){autoBrushPrefs=false;MessageBoxW(window,wide(e.what()).c_str(),L"Preferências de pincel preservadas (arquivo inválido)",MB_OK|MB_ICONWARNING);}
    }
    void saveLocalBrushPrefs(){
        if(brushPrefsPath.empty()||!autoBrushPrefs)return;
        std::filesystem::create_directories(brushPrefsPath.parent_path());
        session->saveBrushPreferences(brushPrefsPath);
    }
    void loadLocalMaterialPrefs(){
        try{if(!materialPrefsPath.empty()&&std::filesystem::exists(materialPrefsPath))session->loadMaterialLibrary(materialPrefsPath);}
        catch(const std::exception& e){autoMaterialPrefs=false;MessageBoxW(window,wide(e.what()).c_str(),L"Biblioteca de materiais preservada (arquivo inválido)",MB_OK|MB_ICONWARNING);}
    }
    void saveLocalMaterialPrefs(){
        if(materialPrefsPath.empty()||!autoMaterialPrefs)return;
        std::filesystem::create_directories(materialPrefsPath.parent_path());
        session->saveMaterialLibrary(materialPrefsPath);
    }
    static std::unique_ptr<EditorSession> artSession(const std::filesystem::path& dir,int canvasSize,bool requireBody){
        auto replacement=std::make_unique<EditorSession>(dir,canvasSize);
        auto& engine=replacement->engine();
        if(!engine.selected(Category::Body)&&!engine.catalog().list(Mode::WholeBody,Category::Body).empty()){
            try{engine.switchMode(Mode::WholeBody);}catch(const std::exception&){if(requireBody)throw;}
        }
        if(requireBody){
            if(!engine.selected(Category::Body))throw std::runtime_error("Pasta sem artes do Avatar. Selecione a pasta que contém assets/Retrato ou assets/corpo_inteiro.");
            // Validate the initial set of PNGs before replacing the document.
            (void)engine.renderPreview(std::min(500,canvasSize));
        }
        return replacement;
    }
    explicit App(HINSTANCE h,std::filesystem::path initial,bool localPrefs=true,int canvasSize=2000,
                 bool restoreArtwork=true,std::filesystem::path prefsOverride={}):instance(h),root(std::move(initial)),useLocalPrefs(localPrefs){
        wchar_t local[MAX_PATH]{};
        if(useLocalPrefs&&SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local))){
            exportPrefsPath=std::filesystem::path(local)/L"AvatarStudio";
            brushPrefsPath=exportPrefsPath/L"brushes.avbrush";materialPrefsPath=exportPrefsPath/L"materials.avmaterial";
        }else if(!prefsOverride.empty())exportPrefsPath=std::move(prefsOverride);
        if(restoreArtwork&&!hasArtRoot(root)&&!exportPrefsPath.empty()){
            auto saved=readPath(exportPrefsPath/L"native-art-root.txt");
            if(!saved.empty())try{
                saved=normalizedArtRoot(std::move(saved));
                session=artSession(saved,canvasSize,true);root=std::move(saved);
            }catch(const std::exception&){/* Removed or damaged catalogue: use the normal startup location. */}
        }
        if(!session)session=artSession(root,canvasSize,false);
        if(useLocalPrefs){loadLocalBrushPrefs();loadLocalMaterialPrefs();}
        loadExportPrefs();
        bgBrush=CreateSolidBrush(background);panelBrush=CreateSolidBrush(panel);
        font=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    void replaceArtRoot(std::filesystem::path dir){
        dir=std::filesystem::absolute(normalizedArtRoot(std::move(dir)));
        auto replacement=artSession(dir,session->engine().canvasSize(),true);
        replacement->copyBrushPreferencesFrom(*session);replacement->copyMaterialLibraryFrom(*session);
        session=std::move(replacement);
        if(exportFolder==root)exportFolder=dir;
        root=std::move(dir);project.clear();resetViews();scrollY=0;
        refreshMaterialList();sync();layout();requestFrame();
        if(!exportPrefsPath.empty())try{writePath(exportPrefsPath/L"native-art-root.txt",root);}
        catch(const std::exception&){error(std::runtime_error("O acervo foi aberto, mas não foi possível memorizar a pasta."));}
    }
    ~App(){DeleteObject(bgBrush);DeleteObject(panelBrush);}
    HWND control(int id)const{for(auto w:widgets)if(w.id==id)return w.hwnd;return nullptr;}
    HWND add(int id,int group,int x,int y,int w,int h,const wchar_t* cls,const wchar_t* text,DWORD style){
        HWND child=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,w,h,group>=0?panelHost:group==-3?catalogHost:window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);
        if(!child)throw std::runtime_error("cannot create native control");
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        widgets.push_back({child,id,group,x,y,w,h,h});return child;
    }
    void button(int id,int group,int x,int y,int w,const wchar_t* name,DWORD style=BS_PUSHBUTTON){add(id,group,x,y,w,29,L"BUTTON",name,style|WS_TABSTOP);}
    void card(int id,int group,int x,int y,int w,int h,const wchar_t* text){add(id,group,x,y,w,h,L"BUTTON",text,BS_OWNERDRAW|WS_TABSTOP);}
    void label(int group,int x,int y,int w,const wchar_t* text){add(0,group,x,y,w,19,L"STATIC",text,SS_LEFT);}
    void combo(int id,int group,int x,int y,int w){add(id,group,x,y,w,300,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);widgets.back().visibleH=29;}
    void item(int id,const wchar_t* text){SendMessageW(control(id),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));}
    void choose(int id,int n){SendMessageW(control(id),CB_SETCURSEL,n,0);}
    int selected(int id)const{return static_cast<int>(SendMessageW(control(id),CB_GETCURSEL,0,0));}
    void check(int id,bool v){SendMessageW(control(id),BM_SETCHECK,v?BST_CHECKED:BST_UNCHECKED,0);}
    bool checked(int id)const{return SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED;}
    void setText(int id,const std::wstring& text){SetWindowTextW(control(id),text.c_str());}
    std::wstring getText(int id)const{
        int length=GetWindowTextLengthW(control(id));std::wstring result(static_cast<std::size_t>(length)+1,L'\0');
        GetWindowTextW(control(id),result.data(),length+1);result.resize(length);return result;
    }
    void editField(int id,int group,int x,int y,int w,int limit){
        auto h=add(id,group,x,y,w,26,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
        SendMessageW(h,EM_SETLIMITTEXT,limit,0);
    }
    void slider(int id,int group,int y,const wchar_t* name,int max){
        label(group,12,y,300,name);
        auto h=add(id,group,12,y+18,303,27,TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP);
        SendMessageW(h,TBM_SETRANGE,TRUE,MAKELPARAM(0,max));
    }
    void slide(int id,int value){SendMessageW(control(id),TBM_SETPOS,TRUE,value);}
    int slideValue(int id)const{return static_cast<int>(SendMessageW(control(id),TBM_GETPOS,0,0));}
    void build(){
        buildMenu();
        canvas=CreateWindowExW(0,canvasClass,L"",WS_CHILD|WS_VISIBLE,0,0,1,1,window,nullptr,instance,this);
        status=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_LEFT,0,0,1,1,window,nullptr,instance,nullptr);
        panelHost=CreateWindowExW(0,panelClass,L"",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN|WS_VSCROLL,0,0,1,1,window,nullptr,instance,this);
        catalogHost=CreateWindowExW(0,panelClass,L"",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN,0,0,1,1,window,nullptr,instance,this);
        if(!canvas||!status||!panelHost||!catalogHost)throw std::runtime_error("cannot create editor layout");
        SendMessageW(status,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        button(Root,-1,12,11,100,L"Artes…");button(Open,-1,118,11,90,L"Abrir…");
        button(Save,-1,214,11,90,L"Salvar…");button(Export,-1,310,11,98,L"Exportar…");
        combo(ModeBox,-1,420,12,140);item(ModeBox,L"Retrato");item(ModeBox,L"Corpo inteiro");
        button(Background,-1,574,11,102,L"Fundo",BS_AUTOCHECKBOX);
        combo(Quality,-1,686,12,125);for(auto t:{L"Prévia 500",L"Prévia 1000",L"Resolução real"})item(Quality,t);choose(Quality,0);
        button(ResetView,-1,818,11,100,L"Enquadrar");
        card(TabParts,-2,8,5,60,29,L"Peças");card(TabColors,-2,72,5,60,29,L"Cores");card(TabEyes,-2,136,5,60,29,L"Olhos");card(TabEffects,-2,200,5,60,29,L"Efeitos");card(TabPaint,-2,264,5,60,29,L"Pintura");
        // The catalogue remains available independently of the inspector tab.
        add(CatalogTitle,-3,8,8,300,22,L"STATIC",L"Categorias",SS_LEFT);
        add(CatalogList,-3,8,34,302,230,L"LISTBOX",L"",LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_TABSTOP|WS_BORDER);
        combo(CategoryBox,-4,0,0,308);for(auto t:categoryNames)item(CategoryBox,t);
        combo(AssetBox,-3,8,270,302);
        card(PiecePrev,-3,8,302,70,29,L"Anterior");card(PieceNone,-3,84,302,144,29,L"Sem peça");card(PieceNext,-3,234,302,76,29,L"Próxima");
        for(int i=0;i<gallerySize;++i)card(Gallery0+i,-3,8+(i%4)*76,337+(i/4)*73,72,69,L"");
        card(GalleryPrev,-3,8,560,70,29,L"Anterior");add(GalleryPage,-3,84,565,144,19,L"STATIC",L"",SS_CENTER);
        card(GalleryNext,-3,234,560,76,29,L"Próxima");

        add(PieceHeading,0,12,49,308,22,L"STATIC",L"Personalização da peça",SS_LEFT);
        card(Color1,0,12,78,308,34,L"Cor principal");card(Color2,0,12,118,308,34,L"Cor secundária");card(Color3,0,12,158,308,34,L"Terceira cor");
        card(PieceColors,0,12,205,308,34,L"Todas as cores e paletas");
        card(PieceFinish,0,12,245,308,34,L"Textura, sombra e acabamento");
        card(PiecePaint,0,12,285,308,34,L"Desenhar / pintar nesta peça");
        card(PieceEyes,0,12,325,308,34,L"Personalizar olhos");
        card(Random,0,12,379,150,32,L"Sortear avatar");card(RandomColor,0,170,379,150,32,L"Sortear cores");
        button(Raw,0,12,420,308,L"Arte original",BS_AUTOCHECKBOX);
        button(EffectsEnabled,0,12,455,308,L"Aplicar efeitos e pintura",BS_AUTOCHECKBOX);

        combo(PaletteFieldBox,-4,0,0,308);
        for(auto name:paletteNames)item(PaletteFieldBox,name);choose(PaletteFieldBox,0);
        constexpr const wchar_t* groups[]={L"Rosto",L"Cabelo",L"Roupa",L"Pés",L"Geral"};
        for(int i=0;i<5;++i)card(ColorGroup0+i,4,12+i*62,48,60,30,groups[i]);
        for(int i=0;i<paletteFieldCount;++i)card(ColorCard0+i,4,12,85,150,32,paletteNames[i]);
        slider(ColorHue,4,264,L"Matiz (0–359°)",359);
        slider(ColorSaturation,4,309,L"Saturação",100);
        slider(ColorValue,4,354,L"Luminosidade (valor)",100);
        add(0,4,12,406,308,19,L"STATIC",L"Paleta de cores",SS_LEFT);
        for(int i=0;i<18;++i)card(Swatch0+i,4,12+(i%9)*34,429+(i/9)*33,30,29,L"");
        editField(PaletteHex,4,12,505,178,7);card(PaletteSet,4,199,503,121,29,L"Aplicar HEX");
        card(PalettePicker,4,12,538,308,34,L"Seletor de cores…");
        combo(PaletteSwatches,-4,0,0,308);
        button(BrowLink,4,12,584,308,L"Sobrancelha acompanha cabelo",BS_AUTOCHECKBOX);
        button(BrowFront,4,12,619,308,L"Sobrancelha sobre o cabelo",BS_AUTOCHECKBOX);
        combo(EffectGroup,-4,0,0,308);
        constexpr const wchar_t* sections[]={L"Luz",L"Pele",L"Texturas",L"Contornos"};
        for(int i=0;i<4;++i)card(EffectCard0+i,1,12+i*78,48,74,29,sections[i]);
        for(auto t:{L"Luz e sombra",L"Pele",L"Textura e acabamento",L"Contornos"})item(EffectGroup,t);
        choose(EffectGroup,0);
        slider(Strength,10,85,L"Sombra",100);slider(Cel,10,130,L"Sombra marcada",100);
        slider(Gloss,10,175,L"Luz de recorte",100);slider(Cast,10,220,L"Sombra projetada",100);
        slider(Angle,10,265,L"Ângulo da luz",360);slider(Volume,10,310,L"Largura / volume",100);
        slider(Elevation,10,355,L"Elevação da luz",70);slider(Warmth,10,400,L"Temperatura (fria / quente)",200);
        button(ShadowColor,10,12,450,308,L"Cor da sombra");
        combo(LightPresetBox,10,12,487,308);
        for(auto t:{L"Presets de iluminação",L"Plano",L"Suave",L"Cartoon",L"Dramático"})item(LightPresetBox,t);choose(LightPresetBox,0);
        slider(Blush,11,85,L"Rubor",100);slider(Spread,11,130,L"Área do rubor",130);
        button(BlushColor,11,12,178,308,L"Cor do rubor");
        slider(Freckles,11,215,L"Quantidade de sardas",100);slider(FreckleOpacity,11,260,L"Opacidade das sardas",100);
        slider(FreckleSize,11,305,L"Tamanho das sardas",375);
        button(FreckleSeed,11,12,354,308,L"Variar posição das sardas");
        add(TextureTarget,12,12,85,308,19,L"STATIC",L"Peça",SS_LEFT);
        combo(EffectTargetBox,12,12,106,308);for(auto t:categoryNames)item(EffectTargetBox,t);
        combo(TextureStyle,12,12,142,308);
        for(auto t:{L"Nenhuma",L"Trama 1",L"Trama 2",L"Trama 3",L"Trama 4",L"Trama 5",L"Trama 6"})item(TextureStyle,t);
        slider(TextureAmount,12,180,L"Intensidade da textura",100);slider(TextureScale,12,225,L"Escala da textura",230);
        slider(FinishShadow,12,270,L"Sombra da peça",100);slider(FinishRim,12,315,L"Luz de recorte da peça",100);
        slider(FinishLine,12,360,L"Contorno da peça",100);
        button(ClearTextures,12,12,414,308,L"Remover texturas automáticas");
        label(13,12,85,308,L"Modo do contorno");combo(LineMode,13,12,106,308);
        for(auto t:{L"Original",L"Cor personalizada",L"Cor do material"})item(LineMode,t);
        slider(LineTolerance,13,145,L"Tolerância",22);
        button(LineColor,13,12,193,308,L"Cor do contorno");
        button(LineEyes,13,12,230,308,L"Aplicar aos olhos",BS_AUTOCHECKBOX);
        button(LineMouth,13,12,266,308,L"Aplicar à boca",BS_AUTOCHECKBOX);
        button(ResetAllEffects,13,12,306,308,L"Restaurar efeitos e pinturas");
        label(3,12,48,308,L"Formato dos olhos");combo(EyeShapeBox,3,12,69,308);
        for(int i=0;i<5;++i)add(Shape0+i,3,12+i*62,103,58,61,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP);
        combo(EyeSideBox,3,12,173,144);item(EyeSideBox,L"Olho esquerdo");item(EyeSideBox,L"Olho direito");
        button(EyeHetero,3,164,169,156,L"Heterocromia",BS_AUTOCHECKBOX);
        button(EyeColor,3,12,205,308,L"Cor da íris");
        constexpr const wchar_t* irisGroups[]={L"Todas",L"Clássicas",L"Anime",L"Fantasia",L"Ninja"};
        for(int i=0;i<5;++i)card(IrisGroup0+i,3,12+i*62,241,60,29,irisGroups[i]);
        for(int i=0;i<8;++i)add(Iris0+i,3,12+(i%4)*78,277+(i/4)*65,74,61,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP);
        button(IrisPrev,3,12,410,72,L"Anterior");add(IrisPage,3,88,417,150,19,L"STATIC",L"",SS_CENTER);
        button(IrisNext,3,248,410,72,L"Próxima");
        slider(EyePupil,3,443,L"Tamanho da pupila (ambos)",70);
        slider(EyeShine,3,488,L"Brilho (ambos)",100);
        button(EyeReset,3,12,536,150,L"Restaurar íris");
        button(EyeLine,3,170,536,150,L"Recolorir contorno",BS_AUTOCHECKBOX);
        button(EyeSuggested,3,12,574,308,L"Usar cor sugerida");
        add(PaintTarget,2,12,48,308,19,L"STATIC",L"Peça para pintar",SS_LEFT);
        combo(PaintCategoryBox,2,12,69,308);for(auto t:categoryNames)item(PaintCategoryBox,t);
        combo(ChannelBox,2,12,103,308);for(auto t:{L"Desenho",L"Textura",L"Sombra",L"Luz"})item(ChannelBox,t);
        label(2,12,137,308,L"Ferramenta de pintura");
        combo(PaintToolBox,2,12,157,308);for(auto t:{L"Pincel livre",L"Linha",L"Retângulo",L"Elipse",L"Estampa única",L"Conta-gotas",L"Balde",L"Seleção retangular",L"Varinha mágica",L"Laço",L"Mover seleção",L"Gradiente / padrão"})item(PaintToolBox,t);
        label(2,12,193,308,L"Ajustes da ferramenta / camada");
        combo(PaintPanel,2,12,213,308);for(auto t:{L"Pincéis",L"Dinâmica do pincel",L"Camada",L"Preenchimento",L"Seleção",L"Transformar",L"Refinar / copiar",L"Alfa / recorte",L"Guias / simetria",L"Gradiente / padrão",L"Materiais / precisão"})item(PaintPanel,t);choose(PaintPanel,0);
        combo(PresetBox,20,12,171,308);
        for(auto preset:brushPresets())item(PresetBox,wide(preset.label).c_str());item(PresetBox,L"Pincel PNG importado");
        add(BrushPreviewBox,20,12,204,308,57,L"STATIC",L"",SS_OWNERDRAW);
        button(BrushColor,20,12,266,133,L"Cor do pincel…");
        editField(BrushHex,20,151,268,91,7);button(BrushHexSet,20,248,266,72,L"Aplicar");
        combo(ImportMode,20,12,300,156);for(auto t:{L"Estampa colorida",L"Máscara alfa",L"Máscara luminância"})item(ImportMode,t);choose(ImportMode,0);
        button(Stamp,20,174,298,146,L"Importar PNG…");
        button(QuickEraser,20,12,334,150,L"Borracha");button(BrushReset,20,170,334,150,L"Restaurar pincel");
        slider(BrushSize,20,369,L"Tamanho (px)",500);slider(BrushFlow,20,411,L"Fluxo",100);
        slider(BrushSoftness,20,453,L"Suavidade",100);
        slider(BrushSpacing,21,171,L"Espaçamento",98);slider(BrushAspect,21,213,L"Formato (proporção)",90);
        slider(BrushRotation,21,255,L"Rotação",360);
        combo(PressureCurveBox,21,12,300,156);for(auto t:{L"Pressão linear",L"Pressão suave",L"Pressão firme"})item(PressureCurveBox,t);
        button(Pressure,21,174,298,146,L"Usar pressão",BS_AUTOCHECKBOX);
        slider(SizePressure,21,334,L"Pressão no tamanho",100);slider(FlowPressure,21,376,L"Pressão no fluxo",100);
        combo(BrushTextureBox,21,12,421,308);for(auto t:{L"Sem textura",L"Granulado",L"Giz",L"Tecido"})item(BrushTextureBox,t);
        slider(BrushTextureAmount,21,453,L"Intensidade da textura",100);
        slider(LayerOpacity,22,171,L"Opacidade da camada",100);slider(LayerBlur,22,216,L"Desfoque da camada",100);
        label(22,12,264,300,L"Mesclagem");combo(LayerBlend,22,12,285,308);
        for(auto t:{L"Normal",L"Multiplicar",L"Sobrepor",L"Luz suave",L"Tela",L"Adicionar"})item(LayerBlend,t);
        button(LayerVisible,22,12,320,150,L"Camada visível",BS_AUTOCHECKBOX);
        button(ClearLayer,22,170,320,150,L"Limpar pintura…");
        button(AdaptivePreview,22,12,362,308,L"Prévia leve durante o traço",BS_AUTOCHECKBOX);check(AdaptivePreview,true);
        button(LayerTint,22,12,397,150,L"Cor do canal…");button(LayerTintRemove,22,170,397,150,L"Cores dos traços");
        editField(LayerTintHex,22,12,440,178,7);button(LayerTintHexSet,22,199,438,121,L"Aplicar HEX");
        combo(LayerTintSwatches,22,12,473,308);item(LayerTintSwatches,L"Cores prontas do canal");
        for(auto t:{L"#B997C6",L"#B88D91",L"#8F9DC0",L"#BA936F",L"#FFF1CC",L"#FFFFFF"})item(LayerTintSwatches,t);
        choose(LayerTintSwatches,0);
        button(SaveBrushPrefs,22,12,542,150,L"Salvar pincéis…");
        button(LoadBrushPrefs,22,170,542,150,L"Carregar pincéis…");
        button(FillColor,23,12,171,308,L"Cor do preenchimento");
        slider(FillTolerance,23,212,L"Tolerância (0–255)",255);
        slider(FillOpacity,23,260,L"Opacidade do balde",100);
        button(FillContiguous,23,12,311,308,L"Somente área conectada",BS_AUTOCHECKBOX);
        button(FillErase,23,12,348,308,L"Apagar área do canal",BS_AUTOCHECKBOX);
        label(23,12,396,308,L"Referência: material e pintura do canal.");
        label(23,12,420,308,L"Respeita a máscara editável da peça.");
        label(24,12,171,308,L"Combinar seleção");
        combo(SelectionModeBox,24,12,192,308);
        for(auto t:{L"Substituir",L"Adicionar",L"Subtrair",L"Interseção"})item(SelectionModeBox,t);
        slider(SelectionTolerance,24,233,L"Tolerância da varinha (0–255)",255);
        button(SelectionContiguous,24,12,282,308,L"Somente área conectada",BS_AUTOCHECKBOX);
        button(SelectAllBtn,24,12,323,150,L"Selecionar tudo");
        button(InvertSelectionBtn,24,170,323,150,L"Inverter");
        button(ClearSelectionBtn,24,12,359,308,L"Desmarcar (Ctrl+D)");
        add(SelectionInfo,24,12,402,308,19,L"STATIC",L"Sem seleção",SS_LEFT);
        button(RefinePanelBtn,24,12,432,308,L"Refinar seleção / copiar pintura…");
        label(25,12,171,308,L"Arraste a seleção ou seus controles.");
        slider(TransformAngle,25,203,L"Rotação (-180° a 180°)",360);
        slider(TransformScaleX,25,255,L"Escala horizontal (10–400%)",390);
        slider(TransformScaleY,25,307,L"Escala vertical (10–400%)",390);
        add(TransformInfo,25,12,359,308,19,L"STATIC",L"",SS_LEFT);
        button(TransformApply,25,12,388,150,L"Aplicar");
        button(TransformReset,25,170,388,150,L"Restaurar");
        combo(TransformSamplingBox,25,12,423,308);
        item(TransformSamplingBox,L"Suave (bilinear)");item(TransformSamplingBox,L"Pixel (vizinho mais próximo)");choose(TransformSamplingBox,0);
        label(25,12,459,308,L"Prévia do canal ativo; Esc para cancelar.");
        slider(RefineRadius,26,171,L"Raio do refinamento (1–32 px)",31);slide(RefineRadius,refineRadius-1);
        add(RefineRadiusInfo,26,12,219,308,19,L"STATIC",L"Raio: 4 px",SS_LEFT);
        button(SelectGrow,26,12,247,150,L"Expandir");button(SelectShrink,26,170,247,150,L"Contrair");
        button(SelectSmooth,26,12,282,308,L"Suavizar contorno");
        label(26,12,328,308,L"Copiar somente a pintura do canal ativo.");
        button(CopyPaint,26,12,354,150,L"Copiar (Ctrl+C)");button(PastePaint,26,170,354,150,L"Colar (Ctrl+V)");
        add(ClipboardInfo,26,12,391,308,19,L"STATIC",L"Área de transferência vazia",SS_LEFT);
        label(26,12,424,308,L"Colar mantém as coordenadas do original.");
        button(AlphaPanelBtn,26,12,450,308,L"Alfa, bordas suaves e recorte…");
        button(SelectAlpha,27,12,171,308,L"Selecionar alfa da pintura");
        slider(FeatherRadius,27,211,L"Raio da borda gradual (1–32 px)",31);slide(FeatherRadius,featherRadius-1);
        add(FeatherRadiusInfo,27,12,259,308,19,L"STATIC",L"Raio: 4 px",SS_LEFT);
        button(SelectFeather,27,12,286,308,L"Suavizar borda (feather)");
        button(CutPaint,27,12,332,150,L"Recortar (Ctrl+X)");button(DeletePaint,27,170,332,150,L"Excluir (Del)");
        label(27,12,379,308,L"Somente a pintura do canal selecionado.");
        label(27,12,404,308,L"Azul indica a cobertura da seleção.");
        label(27,12,429,308,L"Os PNGs originais não serão alterados.");
        combo(GuideModeBox,28,12,171,308);
        for(auto t:{L"Livre",L"Grade magnética",L"Horizontal",L"Vertical",L"Ângulos de 45°"})item(GuideModeBox,t);
        slider(GuideStabilize,28,206,L"Estabilização do traço (0–100)",100);
        slider(GuideGrid,28,255,L"Espaçamento da grade (4–256 px)",252);
        button(GuideVertical,28,12,302,150,L"Espelho vertical",BS_AUTOCHECKBOX);
        button(GuideHorizontal,28,170,302,150,L"Espelho horizontal",BS_AUTOCHECKBOX);
        slider(GuideAxisX,28,335,L"Posição do eixo vertical",100);
        slider(GuideAxisY,28,381,L"Posição do eixo horizontal",100);
        button(GuideVisible,28,12,428,150,L"Exibir guias",BS_AUTOCHECKBOX);
        button(GuideReset,28,170,428,150,L"Restaurar guias");
        label(28,12,464,308,L"Guias não aparecem na exportação.");
        combo(SurfaceModeBox,29,12,171,308);
        for(auto t:{L"Gradiente linear",L"Gradiente radial",L"Listras",L"Xadrez",L"Pontos",L"Repetir PNG",L"Trama de tecido",L"Sarja diagonal",L"Malha de tricô"})item(SurfaceModeBox,t);
        add(SurfacePreviewBox,29,12,202,308,40,L"STATIC",L"",SS_OWNERDRAW);
        button(SurfaceColor1,29,12,246,150,L"Cor inicial");button(SurfaceColor2,29,170,246,150,L"Cor final");
        slider(SurfaceAlpha1,29,278,L"Alfa da cor inicial",100);
        slider(SurfaceAlpha2,29,323,L"Alfa da cor final",100);
        slider(SurfaceOpacity,29,368,L"Opacidade da aplicação",100);
        button(SurfaceImport,29,12,414,182,L"Importar padrão PNG…");button(SurfaceSwap,29,202,414,118,L"Inverter cores");
        button(SurfaceEdit,29,12,445,116,L"Editar última");
        button(SurfaceApply,29,135,445,88,L"Aplicar");button(SurfaceCancel,29,230,445,90,L"Cancelar");
        add(SurfaceInstruction,29,12,478,308,19,L"STATIC",L"Arraste: direção e escala.",SS_LEFT);
        combo(MaterialPresetBox,30,12,171,308);
        editField(MaterialName,30,12,205,308,96);
        button(MaterialSave,30,12,235,150,L"Salvar material");button(MaterialRemove,30,170,235,150,L"Excluir material");
        add(MaterialPreviewBox,30,12,270,308,40,L"STATIC",L"",SS_OWNERDRAW);
        button(MaterialPrecise,30,12,316,308,L"Fixar escala e ângulo ao desenhar",BS_AUTOCHECKBOX);
        label(30,12,349,146,L"Escala / comprimento (px)");label(30,155,349,110,L"Ângulo (°)");
        editField(MaterialLength,30,12,370,132,16);editField(MaterialAngle,30,155,370,82,16);
        button(MaterialSet,30,245,369,75,L"Definir");
        button(MaterialImport,30,12,408,150,L"Importar biblioteca…");button(MaterialExport,30,170,408,150,L"Exportar biblioteca…");
        button(MaterialEdit,30,12,443,116,L"Editar última");button(MaterialApply,30,135,443,88,L"Aplicar");button(MaterialCancel,30,230,443,90,L"Cancelar");
        add(MaterialInfo,30,12,478,308,19,L"STATIC",L"Biblioteca pessoal e materiais prontos.",SS_LEFT);
        refreshMaterialList();
        // A fully labelled tool selector replaces the two squeezed dropdowns.
        for(auto& a:widgets)if(a.group>=20&&a.group<=30)a.y+=76;
        button(Undo,2,12,505,150,L"Desfazer");button(Redo,2,170,505,150,L"Refazer");
        sync();layout();requestFrame();
    }
    static int paletteGroup(int field){
        if(field==0||field==2||field==3||field==8||field==9)return 0;
        if(field==1||field==7||field==12||field==13)return 1;
        if((field>=4&&field<=6)||field==14||(field>=19&&field<=24))return 2;
        if(field>=15&&field<=18)return 3;
        return 4;
    }
    void layoutColors(){
        const int group=paletteGroup(static_cast<int>(currentPaletteField()));
        int slot=0;
        for(auto& a:widgets)if(a.id>=ColorCard0&&a.id<=ColorCardLast&&paletteGroup(a.id-ColorCard0)==group){
            a.x=12+(slot%2)*158;a.y=85+(slot/2)*34;++slot;
        }
        for(int id=ColorGroup0;id<=ColorGroup4;++id)InvalidateRect(control(id),nullptr,TRUE);
    }
    bool activeWidget(const Widget& a)const{
        if(a.id>=ColorCard0&&a.id<=ColorCardLast)return tab==4&&paletteGroup(a.id-ColorCard0)==paletteGroup(static_cast<int>(currentPaletteField()));
        if(a.id>=Swatch0&&a.id<=SwatchLast)return tab==4&&static_cast<std::size_t>(a.id-Swatch0)<palettePresets.size();
        return a.group<0||a.group==tab||(tab==1&&a.group==10+effectGroup)||(tab==2&&a.group==20+paintPanel);
    }
    void layoutPanel(){
        if(!panelHost)return;
        layoutColors();
        if(tab==2){
            int bottom=250;
            for(const auto& a:widgets)if(a.group==20+paintPanel)bottom=std::max(bottom,a.y+a.visibleH+10);
            for(auto& a:widgets)if(a.id==Undo||a.id==Redo)a.y=bottom;
        }
        RECT r{};GetClientRect(panelHost,&r);
        scrollPage=std::max(1,static_cast<int>(r.bottom));
        int context=tab==1?10+effectGroup:tab==2?20+paintPanel:tab;
        if(context!=scrollContext){scrollContext=context;scrollY=0;wheelRemainder=0;}
        int extent=0;
        for(const auto& a:widgets)if(a.group>=0&&activeWidget(a))
            extent=std::max(extent,a.y-panelHeaderHeight+a.visibleH+8);
        scrollLimit=std::max(0,extent-scrollPage);
        scrollY=std::clamp(scrollY,0,scrollLimit);
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
        info.nMin=0;info.nMax=std::max(0,extent-1);info.nPage=static_cast<UINT>(scrollPage);info.nPos=scrollY;
        SetScrollInfo(panelHost,SB_VERT,&info,TRUE);ShowScrollBar(panelHost,SB_VERT,scrollLimit>0);
        for(const auto& a:widgets)if(a.group>=0){
            bool active=activeWidget(a);
            if(active)MoveWindow(a.hwnd,a.x,a.y-panelHeaderHeight-scrollY,a.w,a.h,TRUE);
            ShowWindow(a.hwnd,active?SW_SHOW:SW_HIDE);
        }
        InvalidateRect(panelHost,nullptr,TRUE);
    }
    void scrollPanel(int next){scrollY=std::clamp(next,0,scrollLimit);layoutPanel();}
    void panelWheel(int delta){
        wheelRemainder+=delta;
        int steps=wheelRemainder/WHEEL_DELTA;wheelRemainder%=WHEEL_DELTA;
        if(steps)scrollPanel(scrollY-steps*72);
    }
    bool wheelOverPanel(LPARAM lp)const{
        RECT r{};GetWindowRect(panelHost,&r);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        return PtInRect(&r,p)!=FALSE;
    }
    void panelScroll(WPARAM wp){
        int next=scrollY;
        switch(LOWORD(wp)){
            case SB_LINEUP:next-=28;break;case SB_LINEDOWN:next+=28;break;
            case SB_PAGEUP:next-=scrollPage;break;case SB_PAGEDOWN:next+=scrollPage;break;
            case SB_TOP:next=0;break;case SB_BOTTOM:next=scrollLimit;break;
            case SB_THUMBTRACK:case SB_THUMBPOSITION:{SCROLLINFO info{sizeof(info),SIF_TRACKPOS};GetScrollInfo(panelHost,SB_VERT,&info);next=info.nTrackPos;break;}
            default:return;
        }
        scrollPanel(next);
    }
    void layout(){
        if(!panelHost)return;
        RECT r{};GetClientRect(window,&r);int w=r.right,h=r.bottom;
        const int bar=w<930?90:toolbarHeight;
        const int panelSpace=panelWidth+GetSystemMetrics(SM_CXVSCROLL);
        int panelX=std::max(1,w-panelSpace),body=std::max(1,h-bar-statusHeight);
        // At reduced widths the catalogue is visible on the Pieces tab, while
        // other tabs give the artwork more space.
        const int left=(w>=1000||tab==0)?std::min(catalogWidth,std::max(145,panelX-180)):0;
        ShowWindow(catalogHost,left?SW_SHOW:SW_HIDE);
        if(left){
            MoveWindow(catalogHost,0,bar,left,body,TRUE);
            const int listH=std::clamp(body-310,40,260),base=34+listH+6;
            const int cellW=std::max(24,(left-16)/4),rowH=std::max(30,std::min(86,(body-base-100)/3));
            for(const auto& a:widgets)if(a.group==-3){
                int x=a.x,y=a.y,ww=a.w,hh=a.h;
                if(a.id==CatalogList){ww=left-16;hh=listH;}
                else if(a.id==AssetBox){y=base;ww=left-16;}
                else if(a.id==PiecePrev||a.id==PieceNone||a.id==PieceNext){
                    int unit=(left-16)/4; y=base+33;
                    x=8+(a.id==PiecePrev?0:a.id==PieceNone?unit:3*unit);
                    ww=(a.id==PieceNone?2*unit:unit)-4;
                }else if(a.id>=Gallery0&&a.id<=Gallery11){
                    int index=a.id-Gallery0;x=8+(index%4)*cellW;y=base+68+(index/4)*rowH;ww=cellW-4;hh=rowH-4;
                }else if(a.id==GalleryPrev||a.id==GalleryPage||a.id==GalleryNext){
                    int unit=(left-16)/4;y=base+68+3*rowH;
                    x=8+(a.id==GalleryPrev?0:a.id==GalleryPage?unit:3*unit);
                    ww=(a.id==GalleryPage?2*unit:unit)-4;
                }else ww=left-16;
                MoveWindow(a.hwnd,x,y,ww,hh,TRUE);ShowWindow(a.hwnd,SW_SHOW);
            }
        }
        MoveWindow(canvas,left,bar,std::max(1,panelX-left),body,TRUE);
        view.setArea(std::max(1,panelX-left),body);
        MoveWindow(panelHost,panelX,bar+panelHeaderHeight,std::max(1,w-panelX),std::max(1,body-panelHeaderHeight),TRUE);
        MoveWindow(status,12,std::max(0,h-statusHeight+6),std::max(1,w-24),22,TRUE);
        for(const auto& a:widgets)if(a.group==-4){ShowWindow(a.hwnd,SW_HIDE);}
        else if(a.group==-1||a.group==-2){
            int x=a.group==-1?a.x:panelX+a.x;
            int y=a.group==-1?a.y:bar+a.y;
            if(a.group==-1&&bar!=toolbarHeight&&a.x>=420){x-=408;y+=38;}
            MoveWindow(a.hwnd,x,y,a.w,a.h,TRUE);ShowWindow(a.hwnd,SW_SHOW);
        }
        layoutPanel();
        for(int id:{TabParts,TabColors,TabEyes,TabEffects,TabPaint})InvalidateRect(control(id),nullptr,TRUE);
        for(int id=EffectCard0;id<=EffectCardLast;++id)InvalidateRect(control(id),nullptr,TRUE);
        InvalidateRect(window,nullptr,TRUE);InvalidateRect(canvas,nullptr,FALSE);
    }
    Rect viewport()const{return view.artwork();}
    static std::size_t modeIndex(Mode m){return m==Mode::Portrait?0:1;}
    void resetViews(){view.reset();for(auto& v:modeViews)v.reset();brushCursor.reset();}
    void switchMode(Mode next){
        auto previous=session->engine().mode();if(previous==next)return;
        session->setMode(next);
        modeViews[modeIndex(previous)]=view;view=modeViews[modeIndex(next)];
        RECT r{};GetClientRect(canvas,&r);view.setArea(r.right,r.bottom);brushCursor.reset();
        scrollY=0;
    }
    void refreshGallery(){
        auto& e=session->engine();const auto& list=e.catalog().list(e.mode(),session->category());
        int count=static_cast<int>(list.size()),pages=std::max(1,(count+gallerySize-1)/gallerySize);
        galleryPage=std::clamp(galleryPage,0,pages-1);
        for(int i=0;i<gallerySize;++i){
            int ordinal=galleryPage*gallerySize+i+1;
            thumbs[i].reset();
            if(ordinal<=count){
                try{thumbs[i]=session->assetThumbnail(ordinal,96);}catch(const std::exception&){/* unavailable asset placeholder */}
            }
            EnableWindow(control(Gallery0+i),ordinal<=count);
            InvalidateRect(control(Gallery0+i),nullptr,TRUE);
        }
        setText(GalleryPage,std::to_wstring(galleryPage+1)+L" / "+std::to_wstring(pages));
        EnableWindow(control(GalleryPrev),galleryPage>0);EnableWindow(control(GalleryNext),galleryPage+1<pages);
    }
    std::vector<int> visibleIrisIds()const{
        std::vector<int> result;
        for(int id:eyeStyleIds()){
            int group=id<=13?1:id<=21?3:id<=29?2:4;
            if(!irisGroup||irisGroup==group)result.push_back(id);
        }
        return result;
    }
    void refreshIris(){
        if(tab!=3)return;
        const auto ids=visibleIrisIds();
        const int pages=std::max(1,static_cast<int>((ids.size()+7)/8));
        irisPage=std::clamp(irisPage,0,pages-1);
        for(int i=0;i<8;++i){
            const auto index=static_cast<std::size_t>(irisPage*8+i);
            irisThumbs[i].reset();
            if(index<ids.size())irisThumbs[i]=session->eyeThumbnail(eyeSide,ids[index],64);
            EnableWindow(control(Iris0+i),index<ids.size());InvalidateRect(control(Iris0+i),nullptr,TRUE);
        }
        setText(IrisPage,std::to_wstring(irisPage+1)+L" / "+std::to_wstring(pages));
        EnableWindow(control(IrisPrev),irisPage>0);EnableWindow(control(IrisNext),irisPage+1<pages);
        for(int id=IrisGroup0;id<=IrisGroupLast;++id)InvalidateRect(control(id),nullptr,TRUE);
    }
    void refreshEyes(){
        if(tab!=3)return;
        auto& e=session->engine();
        const auto& list=e.catalog().list(e.mode(),Category::Eyes);
        SendMessageW(control(EyeShapeBox),CB_RESETCONTENT,0,0);item(EyeShapeBox,L"Sem peça");
        for(const auto& a:list)item(EyeShapeBox,a.filename.c_str());
        choose(EyeShapeBox,e.selected(Category::Eyes));
        for(int i=0;i<5;++i){
            shapeThumbs[i].reset();
            bool available=static_cast<std::size_t>(i)<list.size();
            if(available)try{shapeThumbs[i]=session->assetThumbnail(Category::Eyes,i+1,64);}catch(const std::exception&){}
            EnableWindow(control(Shape0+i),available);InvalidateRect(control(Shape0+i),nullptr,TRUE);
        }
        const auto& eyes=e.state().eyes;
        choose(EyeSideBox,eyeSide==EyeSide::Right?1:0);check(EyeHetero,eyes.heterochromia);
        setText(EyeColor,L"Cor da íris   "+hex(session->eyeColor(eyeSide)));
        EnableWindow(control(EyeSuggested),suggestedEyeColor(session->eyeStyle(eyeSide)).has_value());
        slide(EyePupil,static_cast<int>(std::lround(eyes.pupil*100))-15);
        slide(EyeShine,static_cast<int>(std::lround(eyes.shine*100)));
        const auto ids=visibleIrisIds();
        auto it=std::find(ids.begin(),ids.end(),session->eyeStyle(eyeSide));
        irisPage=it==ids.end()?0:static_cast<int>(it-ids.begin())/8;
        refreshIris();
    }
    bool drawGallery(const DRAWITEMSTRUCT& draw){
        int id=static_cast<int>(draw.CtlID),ordinal=0;
        if(id==SurfacePreviewBox||id==MaterialPreviewBox){
            RECT r=draw.rcItem;FillRect(draw.hDC,&r,panelBrush);InflateRect(&r,-3,-3);
            if(surfacePreviewImage)drawImage(draw.hDC,*surfacePreviewImage,r,true);
            return true;
        }
        if(id==BrushPreviewBox){
            RECT r=draw.rcItem;FillRect(draw.hDC,&r,panelBrush);InflateRect(&r,-3,-3);
            if(brushPreviewImage)drawImage(draw.hDC,*brushPreviewImage,r,true);
            return true;
        }
        if((id>=ColorCard0&&id<=ColorCardLast)||(id>=Swatch0&&id<=SwatchLast)||
           (id>=ColorGroup0&&id<=ColorGroup4)||(id>=EffectCard0&&id<=EffectCardLast)||(id>=IrisGroup0&&id<=IrisGroupLast)||
           id==TabParts||id==TabColors||id==TabEffects||id==TabEyes||id==TabPaint||
           id==PiecePrev||id==PieceNext||id==PieceNone||id==GalleryPrev||id==GalleryNext||
           id==PieceColors||id==PieceFinish||id==PiecePaint||id==PieceEyes||
           id==Random||id==RandomColor||id==PaletteSet||id==PalettePicker||(id>=Color1&&id<=Color3)){
            RECT rr=draw.rcItem,txt=rr;
            bool active=(id==TabParts&&tab==0)||(id==TabEffects&&tab==1)||(id==TabPaint&&tab==2)||(id==TabEyes&&tab==3)||(id==TabColors&&tab==4)||
                (id>=ColorGroup0&&id<=ColorGroup4&&paletteGroup(static_cast<int>(currentPaletteField()))==id-ColorGroup0)||
                (id>=EffectCard0&&id<=EffectCardLast&&effectGroup==id-EffectCard0)||
                (id>=IrisGroup0&&id<=IrisGroupLast&&irisGroup==id-IrisGroup0)||
                (id>=ColorCard0&&id<=ColorCardLast&&static_cast<int>(currentPaletteField())==id-ColorCard0);
            auto bg=CreateSolidBrush(active?RGB(43,87,101):(draw.itemState&ODS_SELECTED)?RGB(57,65,73):RGB(51,57,64));
            FillRect(draw.hDC,&rr,bg);DeleteObject(bg);
            auto border=CreateSolidBrush(active?RGB(113,183,199):RGB(79,88,96));FrameRect(draw.hDC,&rr,border);DeleteObject(border);
            std::optional<Pixel> color;
            if(id>=ColorCard0&&id<=ColorCardLast)color=paletteColor(session->engine().state().palette,static_cast<PaletteField>(id-ColorCard0));
            else if(id>=Swatch0&&id<=SwatchLast&&static_cast<std::size_t>(id-Swatch0)<palettePresets.size())color=palettePresets[id-Swatch0];
            else if(id>=Color1&&id<=Color3&&static_cast<unsigned>(id-Color1)<session->colorCount())color=session->color(id-Color1);
            if(color){RECT chip=rr;InflateRect(&chip,-5,-5);
                if(id<Swatch0||id>SwatchLast){chip.right=chip.left+22;txt.left+=31;}
                HBRUSH fill=CreateSolidBrush(RGB(color->r,color->g,color->b));FillRect(draw.hDC,&chip,fill);DeleteObject(fill);
                FrameRect(draw.hDC,&chip,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            }
            auto name=getText(id);InflateRect(&txt,-4,-2);
            SetBkMode(draw.hDC,TRANSPARENT);SetTextColor(draw.hDC,draw.itemState&ODS_DISABLED?RGB(141,147,153):foreground);SelectObject(draw.hDC,font);
            DrawTextW(draw.hDC,name.c_str(),-1,&txt,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_END_ELLIPSIS);
            if(draw.itemState&ODS_FOCUS){InflateRect(&rr,-3,-3);DrawFocusRect(draw.hDC,&rr);}
            return true;
        }
        const std::optional<Image>* thumbnail=nullptr;
        bool active=false;
        if(id>=Gallery0&&id<=Gallery11){
            int index=id-Gallery0;thumbnail=&thumbs[index];ordinal=galleryPage*gallerySize+index+1;
            active=session->engine().selected(session->category())==ordinal;
        }else if(id>=Shape0&&id<=Shape4){
            int index=id-Shape0;thumbnail=&shapeThumbs[index];ordinal=index+1;
            active=session->engine().selected(Category::Eyes)==ordinal;
        }else if(id>=Iris0&&id<=Iris7){
            int index=id-Iris0;thumbnail=&irisThumbs[index];
            auto pos=static_cast<std::size_t>(irisPage*8+index);const auto ids=visibleIrisIds();
            if(pos<ids.size()){ordinal=ids[pos];active=session->eyeStyle(eyeSide)==ordinal;}
        }else return false;
        RECT r=draw.rcItem;FillRect(draw.hDC,&r,panelBrush);
        HBRUSH border=CreateSolidBrush(active?RGB(102,174,225):RGB(79,86,94));
        FrameRect(draw.hDC,&r,border);DeleteObject(border);
        if(*thumbnail){
            int side=std::min(r.right-r.left-8,r.bottom-r.top-17);
            RECT dest{(r.left+r.right-side)/2,r.top+3,(r.left+r.right+side)/2,r.top+3+side};
            drawImage(draw.hDC,**thumbnail,dest);
        }
        if(IsWindowEnabled(draw.hwndItem)){
            constexpr std::array<const wchar_t*,39> irisNames={L"Plano",L"Clássico",L"Degradê",L"Cristal",L"Estrela",L"Felino",L"Brilhante",L"Coração",
                L"Abismo",L"Galáxia",L"Anel",L"Solar",L"Gelo",L"Hipnose",L"Eclipse",L"Vórtice",L"Selo astral",L"Oráculo",L"Fenda",L"Prisma",
                L"Runas",L"Aurora",L"Shoujo",L"Anime clássico",L"Mágico",L"Sombrio",L"Divino",L"Retrô",L"Demônio",L"Kawaii",L"Sharingan",
                L"Mangekyo I",L"Mangekyo II",L"Rinnegan",L"Byakugan",L"Tenseigan",L"Modo sábio",L"Kurama",L"Seis caminhos"};
            std::wstring label=id>=Iris0&&id<=Iris7&&ordinal>=0&&ordinal<39?irisNames[ordinal]:std::to_wstring(ordinal);RECT line{r.left+2,r.bottom-15,r.right-2,r.bottom-1};
            int state=SaveDC(draw.hDC);
            SetBkMode(draw.hDC,TRANSPARENT);SetTextColor(draw.hDC,foreground);SelectObject(draw.hDC,font);
            DrawTextW(draw.hDC,label.c_str(),-1,&line,DT_CENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            if(state)RestoreDC(draw.hDC,state);
        }
        if(draw.itemState&ODS_FOCUS){InflateRect(&r,-2,-2);DrawFocusRect(draw.hDC,&r);}
        return true;
    }
    void refreshAssets(){
        auto& e=session->engine();auto c=session->category();
        const int top=static_cast<int>(SendMessageW(control(CatalogList),LB_GETTOPINDEX,0,0));
        SendMessageW(control(CatalogList),WM_SETREDRAW,FALSE,0);
        SendMessageW(control(CatalogList),LB_RESETCONTENT,0,0);
        int total=0;
        for(int i=0;i<14;++i){
            auto cat=static_cast<Category>(i+1);
            const int n=static_cast<int>(e.catalog().list(e.mode(),cat).size());total+=n;
            auto line=std::wstring(categoryNames[i])+L"   "+std::to_wstring(e.selected(cat))+L" / "+std::to_wstring(n);
            SendMessageW(control(CatalogList),LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
        }
        SendMessageW(control(CatalogList),LB_SETCURSEL,static_cast<int>(c)-1,0);
        RECT catalogRect{};GetClientRect(control(CatalogList),&catalogRect);
        int rowHeight=static_cast<int>(SendMessageW(control(CatalogList),LB_GETITEMHEIGHT,0,0));
        if(top>=0&&rowHeight>0&&static_cast<int>(c)-1>=top&&static_cast<int>(c)-1<top+std::max(1,static_cast<int>(catalogRect.bottom)/rowHeight))
            SendMessageW(control(CatalogList),LB_SETTOPINDEX,top,0);
        SendMessageW(control(CatalogList),WM_SETREDRAW,TRUE,0);InvalidateRect(control(CatalogList),nullptr,TRUE);
        setText(CatalogTitle,L"Peças do catálogo — "+std::to_wstring(total)+L" artes");
        SendMessageW(control(AssetBox),CB_RESETCONTENT,0,0);
        const auto& list=e.catalog().list(e.mode(),c);
        bool allowNone=c!=Category::Body||list.empty();
        if(allowNone)item(AssetBox,L"Sem peça");
        for(const auto& a:list)item(AssetBox,a.filename.c_str());
        choose(AssetBox,allowNone?e.selected(c):e.selected(c)-1);
        EnableWindow(control(AssetBox),!list.empty());
        EnableWindow(control(PiecePrev),!list.empty());EnableWindow(control(PieceNext),!list.empty());
        EnableWindow(control(PieceNone),c!=Category::Body&&e.selected(c)>0);
        setText(PieceHeading,std::wstring(categoryNames[static_cast<int>(c)-1])+L" — "+std::to_wstring(e.selected(c))+L" / "+std::to_wstring(list.size()));
        EnableWindow(control(PieceFinish),e.selected(c)>0);
        EnableWindow(control(PiecePaint),session->canPaint());
        galleryPage=std::max(0,(e.selected(c)-1)/gallerySize);refreshGallery();
        for(unsigned i=0;i<3;++i){
            bool enabled=i<session->colorCount();EnableWindow(control(Color1+i),enabled);
            setText(Color1+i,enabled?(std::wstring(L"Cor ")+std::to_wstring(i+1)+L"   "+hex(session->color(i))):L"—");
        }
    }
    void sync(){
        auto& e=session->engine();
        choose(ModeBox,e.mode()==Mode::Portrait?0:1);choose(CategoryBox,static_cast<int>(session->category())-1);
        syncPalette();syncTextureLabels();
        check(Background,e.state().backgroundOn);check(Raw,e.state().rawPreview);check(EffectsEnabled,e.state().effectsEnabled);
        bool hasBody=e.selected(Category::Body)>0;
        EnableWindow(control(Export),hasBody);
        if(auto menu=GetMenu(window))EnableMenuItem(menu,Export,MF_BYCOMMAND|(hasBody?MF_ENABLED:MF_GRAYED));
        refreshAssets();
        const auto& f=e.state().effects;
        slide(Strength,int(f.strength*100));slide(Cel,int(f.cel*100));slide(Gloss,int(f.gloss*100));slide(Cast,int(f.castStrength*100));
        slide(Angle,int(std::fmod(f.angle+360.f,360.f)));slide(Volume,int(f.volume*100));slide(Blush,int(f.blush*100));
        slide(Elevation,int(std::lround(f.elevation))-15);slide(Warmth,int(std::lround(f.warmth*100))+100);
        slide(Spread,int(std::lround(f.spread*1000))-20);slide(Freckles,f.freckles);
        slide(FreckleOpacity,int(std::lround(f.freckleOpacity*100)));slide(FreckleSize,int(std::lround(f.freckleSize*100))-25);
        choose(LineMode,f.lineMode);slide(LineTolerance,int(std::lround(f.lineTolerance*100))-2);
        check(LineEyes,f.lineEyes);check(EyeLine,f.lineEyes);check(LineMouth,f.lineMouth);
        const auto& palette=e.state().palette;
        setText(ShadowColor,L"Cor da sombra   "+hex(palette.shadowColor));
        setText(BlushColor,L"Cor do rubor   "+hex(palette.blushColor));
        setText(LineColor,L"Cor do contorno   "+hex(palette.lineColor));
        bool has=e.selected(session->category())>0;
        setText(TextureTarget,has?L"Peça selecionada":L"Categoria sem peça selecionada");
        choose(EffectTargetBox,static_cast<int>(session->category())-1);
        for(int id:{TextureStyle,TextureAmount,TextureScale,FinishShadow,FinishRim,FinishLine})EnableWindow(control(id),has);
        bool face=session->category()>=Category::Eyes&&session->category()<=Category::Nose;
        if(face)for(int id:{TextureStyle,TextureAmount,TextureScale})EnableWindow(control(id),FALSE);
        if(has){
            const auto& finish=e.finish(session->category());
            choose(TextureStyle,std::min(finish.textureStyle,static_cast<int>(SendMessageW(control(TextureStyle),CB_GETCOUNT,0,0))-1));slide(TextureAmount,int(finish.textureAmount*100));
            slide(TextureScale,int(std::lround(finish.textureScale*100))-70);
            slide(FinishShadow,int(finish.shadow*100));slide(FinishRim,int(finish.rim*100));slide(FinishLine,int(finish.line*100));
        }
        refreshEyes();syncPaint();
    }
    void refreshBrushPreview(){
        if(tab==2&&paintPanel==0){
            brushPreviewImage=session->brushPreview(300,55);
            InvalidateRect(control(BrushPreviewBox),nullptr,TRUE);
        }
    }
    void syncHistory(){
        EnableWindow(control(Undo),session->editingSurface()||(session->canPaint()&&session->canUndo()));
        EnableWindow(control(Redo),!session->editingSurface()&&session->canPaint()&&session->canRedo());
        EnableWindow(control(ClearLayer),session->canPaint()&&(session->canUndo()||session->canRedo()));
        syncSurfaceEditControls();
    }
    void resetTransformSettings(){
        auto sampling=transformSettings.sampling;transformSettings={};transformSettings.sampling=sampling;
    }
    bool transformPanelActive()const{
        return tab==2&&paintPanel==5&&session->paintTool()==PaintTool::TransformMove&&session->selection()&&session->selection()->pixelCount()&&session->canPaint()&&session->layerVisible();
    }
    std::optional<SelectionTransform> displayedTransform()const{
        if(auto t=session->pendingSelectionTransform())return t;
        if(transformPanelActive())return transformSettings;
        return {};
    }
    bool hasTransform(SelectionTransform t)const{
        return t.dx!=0||t.dy!=0||t.angle!=0||t.scaleX!=1||t.scaleY!=1;
    }
    // The rotation handle is offset by a fixed number of screen pixels, independent of zoom.
    std::vector<POINT> transformHandles(SelectionTransform t)const{
        if(!session->selection()||!session->selection()->pixelCount())return {};
        auto path=transformOutline(*session->selection(),t);auto dest=viewport();
        double scale=dest.width()/static_cast<double>(session->engine().canvasSize());
        std::vector<POINT> points;points.reserve(5);
        for(std::size_t i=0;i<4;++i)points.push_back({dest.x0+static_cast<LONG>(std::lround(path[i].x*scale)),dest.y0+static_cast<LONG>(std::lround(path[i].y*scale))});
        double angle=t.angle*3.14159265358979323846/180;
        points.push_back({static_cast<LONG>(std::lround((points[0].x+points[1].x)*.5+24*std::sin(angle))),
                          static_cast<LONG>(std::lround((points[0].y+points[1].y)*.5-24*std::cos(angle)))});
        return points;
    }
    void syncTransform(){
        auto t=session->pendingSelectionTransform().value_or(transformSettings);
        slide(TransformAngle,static_cast<int>(std::lround(t.angle))+180);
        slide(TransformScaleX,static_cast<int>(std::lround(t.scaleX*100))-10);
        slide(TransformScaleY,static_cast<int>(std::lround(t.scaleY*100))-10);
        choose(TransformSamplingBox,t.sampling==TransformSampling::Bilinear?0:1);
        setText(TransformInfo,std::to_wstring(static_cast<int>(t.angle))+L"°  |  "+
            std::to_wstring(static_cast<int>(std::lround(t.scaleX*100)))+L"% × "+
            std::to_wstring(static_cast<int>(std::lround(t.scaleY*100)))+L"%");
    }
    void syncSelection(){
        const auto& mask=session->selection();
        if(mask!=transformSelectionToken){transformSelectionToken=mask;resetTransformSettings();}
        setText(SelectionInfo,mask?(mask->hasCoverage()?L"Seleção suave: ":L"Selecionados: ")+std::to_wstring(mask->pixelCount())+L" px":L"Sem seleção (pintura livre)");
        EnableWindow(control(ClearSelectionBtn),static_cast<bool>(mask));
        EnableWindow(control(InvertSelectionBtn),static_cast<bool>(mask));
        bool enabled=mask&&mask->pixelCount()&&session->canPaint()&&session->layerVisible();
        for(int id:{TransformAngle,TransformScaleX,TransformScaleY,TransformApply,TransformReset,TransformSamplingBox})EnableWindow(control(id),enabled);
        for(int id:{SelectGrow,SelectShrink,SelectSmooth,RefineRadius})EnableWindow(control(id),mask&&session->canPaint());
        bool editable=session->canPaint()&&session->layerVisible();
        EnableWindow(control(SelectAlpha),session->canPaint());
        for(int id:{FeatherRadius,SelectFeather})EnableWindow(control(id),mask&&mask->pixelCount());
        for(int id:{CutPaint,DeletePaint})EnableWindow(control(id),editable&&mask&&mask->pixelCount());
        EnableWindow(control(CopyPaint),editable&&(!mask||mask->pixelCount()));
        EnableWindow(control(PastePaint),editable&&session->hasClipboard());
        auto b=session->clipboardBounds();
        setText(ClipboardInfo,session->hasClipboard()?L"Pintura copiada: "+std::to_wstring(b.width())+L" × "+std::to_wstring(b.height())+L" px":L"Área de transferência vazia");
        syncTransform();
    }
    void syncAssist(){
        const auto& a=session->drawingAssist();
        choose(GuideModeBox,static_cast<int>(a.guide));slide(GuideGrid,int(a.gridSpacing)-4);
        slide(GuideStabilize,a.stabilization);check(GuideVertical,a.verticalSymmetry);check(GuideHorizontal,a.horizontalSymmetry);
        slide(GuideAxisX,int(std::lround(a.axisX*100)));slide(GuideAxisY,int(std::lround(a.axisY*100)));check(GuideVisible,a.showGuides);
    }
    void refreshMaterialList(int choice=0){
        SendMessageW(control(MaterialPresetBox),CB_RESETCONTENT,0,0);item(MaterialPresetBox,L"Escolha um material…");
        for(const auto& p:builtInSurfacePresets())item(MaterialPresetBox,(L"Pronto: "+wide(p.name)).c_str());
        for(const auto& p:session->customMaterials())item(MaterialPresetBox,(L"Meu: "+wide(p.name)).c_str());
        choose(MaterialPresetBox,std::clamp(choice,0,static_cast<int>(builtInSurfacePresets().size()+session->customMaterials().size())));
        syncMaterialRemove();
    }
    void syncMaterialRemove(){
        EnableWindow(control(MaterialRemove),selected(MaterialPresetBox)>static_cast<int>(builtInSurfacePresets().size()));
    }
    void syncMaterialGeometry(){
        auto g=session->surfaceGeometry();check(MaterialPrecise,g.precise);
        setText(MaterialLength,decimal(g.length));setText(MaterialAngle,decimal(g.angle));
    }
    void syncSurfaceEditControls(){
        bool editing=session->editingSurface();
        for(int id:{SurfaceEdit,MaterialEdit})EnableWindow(control(id),!editing&&session->canEditLastSurface());
        for(int id:{SurfaceApply,MaterialApply})EnableWindow(control(id),editing&&!session->strokeActive());
        for(int id:{SurfaceCancel,MaterialCancel})EnableWindow(control(id),editing);
        setText(MaterialInfo,editing?L"Edite os valores e confirme em Aplicar.":L"Biblioteca pessoal e materiais prontos.");
        setText(SurfaceInstruction,editing?L"Redesenhe o eixo e confirme em Aplicar.":L"Arraste: direção e escala.");
    }
    void syncSurface(){
        const auto& style=session->surfaceStyle();
        choose(SurfaceModeBox,static_cast<int>(style.mode));
        setText(SurfaceColor1,L"Cor 1  "+hex(style.first));setText(SurfaceColor2,L"Cor 2  "+hex(style.second));
        slide(SurfaceAlpha1,static_cast<int>(std::lround(style.first.a*100.f/255)));
        slide(SurfaceAlpha2,static_cast<int>(std::lround(style.second.a*100.f/255)));
        slide(SurfaceOpacity,static_cast<int>(std::lround(style.opacity*100)));
        bool colors=style.mode!=SurfaceMode::ImagePattern;
        for(int id:{SurfaceColor1,SurfaceColor2,SurfaceAlpha1,SurfaceAlpha2,SurfaceSwap})EnableWindow(control(id),colors);
        if(tab==2&&(paintPanel==9||paintPanel==10)){
            surfacePreviewImage=surfacePreview(style,300,34);InvalidateRect(control(SurfacePreviewBox),nullptr,TRUE);InvalidateRect(control(MaterialPreviewBox),nullptr,TRUE);
        }
        syncMaterialGeometry();syncSurfaceEditControls();
    }
    bool importSurface(){
        auto path=dialogFile(window,false,L"Imagem PNG (*.png)\0*.png\0\0",L"png");
        if(path.empty())return false;
        session->importSurfaceImage(path);return true;
    }
    void syncPaint(){
        syncAssist();syncSurface();
        choose(PaintToolBox,static_cast<int>(session->paintTool()));
        choose(PaintCategoryBox,static_cast<int>(session->category())-1);
        choose(ChannelBox,static_cast<int>(session->channel()));
        const auto& b=session->brush();
        choose(PresetBox,static_cast<int>(session->activePresetIndex()));
        setText(BrushColor,L"Cor do pincel…");setText(BrushHex,hex(b.color));
        setText(FillColor,L"Cor do preenchimento   "+hex(b.color));
        const auto& fill=session->fillOptions();
        slide(FillTolerance,fill.tolerance);slide(FillOpacity,int(fill.opacity*100));
        check(FillContiguous,fill.contiguous);check(FillErase,fill.erase);
        choose(SelectionModeBox,static_cast<int>(session->selectionMode()));
        slide(SelectionTolerance,fill.tolerance);check(SelectionContiguous,fill.contiguous);syncSelection();
        SendMessageW(control(BrushSize),TBM_SETRANGEMAX,TRUE,b.image.get()?2000:500);
        slide(BrushSize,int(b.size));slide(BrushFlow,int(b.flow*100));slide(BrushSoftness,int(b.softness*100));
        slide(BrushRotation,int(std::fmod(b.rotation+360.f,360.f)));
        slide(BrushSpacing,int(std::lround(b.spacing*100))-2);slide(BrushAspect,int(std::lround(b.aspect*100))-10);
        choose(PressureCurveBox,static_cast<int>(b.pressureCurve));check(Pressure,b.usePressure);
        slide(SizePressure,int(b.sizePressure*100));slide(FlowPressure,int(b.flowPressure*100));
        choose(BrushTextureBox,static_cast<int>(b.texture));slide(BrushTextureAmount,int(b.textureAmount*100));
        setText(QuickEraser,b.erase?L"Voltar ao pincel":L"Borracha");
        bool paint=session->canPaint(),visible=session->layerVisible();
        setText(PaintTarget,paint?(visible?L"Peça para pintar":L"Camada oculta"):L"Selecione uma peça editável");
        for(int id:{ChannelBox,PresetBox,BrushColor,BrushHex,BrushHexSet,BrushSize,BrushFlow,BrushSoftness,BrushRotation,LayerOpacity,Stamp,Pressure,LayerBlend,BrushReset,
                    QuickEraser,ImportMode,BrushSpacing,BrushAspect,PressureCurveBox,SizePressure,FlowPressure,BrushTextureBox,BrushTextureAmount,LayerBlur,LayerVisible,FillColor,FillTolerance,FillOpacity,FillContiguous,FillErase})
            EnableWindow(control(id),paint);
        slide(LayerOpacity,int(session->layerOpacity()*100));slide(LayerBlur,int(session->layerBlur()*100));
        choose(LayerBlend,static_cast<int>(session->layerBlend())-1);check(LayerVisible,visible);check(AdaptivePreview,adaptivePreview);
        auto tint=session->layerTint();bool manual=paint&&(session->channel()==Channel::Shadow||session->channel()==Channel::Light);
        for(int id:{LayerTint,LayerTintHex,LayerTintHexSet,LayerTintSwatches})EnableWindow(control(id),manual);
        EnableWindow(control(LayerTintRemove),manual&&tint.has_value());
        setText(LayerTint,tint?L"Cor "+hex(*tint):L"Cor do canal…");
        setText(LayerTintHex,hex(tint.value_or(session->channel()==Channel::Shadow?Pixel{185,151,198,255}:Pixel{255,241,204,255})));
        choose(LayerTintSwatches,0);
        syncHistory();refreshBrushPreview();
    }
    void importBrush(){
        auto path=dialogFile(window,false,L"Imagem PNG (*.png)\0*.png\0\0",L"png");
        if(path.empty())return;
        int mode=selected(ImportMode);
        session->stampImage(path,mode==1?ImageBrushMode::AlphaMask:mode==2?ImageBrushMode::LuminanceMask:ImageBrushMode::ColorStamp);
    }
    bool beginPaint(int x,int y,float pressure=1){
        if(tab!=2)return false;
        if(transformPanelActive()){
            auto handles=transformHandles(transformSettings);std::optional<TransformHandle> handle;
            // Prefer rotation when small selections result in overlapping handles.
            for(int i=static_cast<int>(handles.size())-1;i>=0;--i){
                if(std::abs(handles[i].x-x)<=8&&std::abs(handles[i].y-y)<=8){handle=static_cast<TransformHandle>(i);break;}
            }
            return session->beginTransformDrag(viewport(),x,y,transformSettings,handle);
        }
        if(session->paintTool()==PaintTool::MagicWand){
            if(session->wandAt(viewport(),x,y)){syncSelection();requestFrame();}
            return false;
        }
        if(session->paintTool()==PaintTool::Fill){
            if(session->fillAt(viewport(),x,y)){enableEffects();requestFrame();}
            return false;
        }
        if(session->paintTool()==PaintTool::Eyedropper){
            if(session->pickBrushColor(viewport(),x,y,frameSize>0?frameSize:previewSize))syncPaint();
            return false;
        }
        auto began=session->beginStroke(viewport(),x,y,pressure);
        if(began&&session->paintTool()!=PaintTool::SelectRectangle&&session->paintTool()!=PaintTool::Lasso){enableEffects();requestFrame();}
        return began;
    }
    void finishPaint(){
        bool transforming=session->pendingSelectionTransform().has_value();
        session->endStroke();
        if(transforming){resetTransformSettings();syncTransform();}
        if(session->paintTool()==PaintTool::Surface)syncMaterialGeometry();
    }
    void cancelPaint(){
        session->cancelStroke();resetTransformSettings();syncTransform();syncSurface();requestFrame();
    }
    void inputFrame(){
        if(session->pendingSelectionTransform()){syncTransform();requestFrame();}
        else if(session->editingSurface()||(session->shapeActive()&&session->paintTool()==PaintTool::Surface))requestFrame();
        else if(session->shapeActive())InvalidateRect(canvas,nullptr,FALSE);
        else requestFrame();
    }
    void requestFrame(){if(!pending&&!closing){pending=true;SetTimer(window,1,20,nullptr);}}
    void render(){
        pending=false;KillTimer(window,1);
        syncSelection();
        auto& e=session->engine();int size=session->previewResolution(previewSize,adaptivePreview);
        auto t=displayedTransform();
        bool preview=t&&hasTransform(*t);
        bool surfaceDraft=tab==2&&session->pendingSurface().has_value();
        if((preview&&adaptivePreview)||surfaceDraft)size=std::min(size,500);
        bool previewLimited=false;
        auto image=[&]{
            if(surfaceDraft){
                try{return session->renderSurfacePreview(size);}
                catch(const std::length_error&){previewLimited=true;}
            }
            if(preview){
                try{return session->renderTransformPreview(size,*t);}
                catch(const std::length_error&){previewLimited=true;}
            }
            return e.renderPreview(size);
        }();
        frameSize=image.width();pixels.resize(image.pixels().size());
        auto softMask=session->selection();
        bool showCoverage=tab==2&&!preview&&!surfaceDraft&&softMask&&softMask->hasCoverage();
        int native=e.canvasSize();
        for(int y=0;y<frameSize;++y)for(int x=0;x<frameSize;++x){
            auto p=image.at(x,y);unsigned checker=((x/std::max(1,frameSize/24)+y/std::max(1,frameSize/24))%2)?72:57;
            auto blend=[&](unsigned c){return (c*p.a+checker*(255-p.a)+127)/255;};
            unsigned b=blend(p.b),g=blend(p.g),r=blend(p.r);
            if(showCoverage){
                unsigned q=softMask->coverage(x*native/frameSize,y*native/frameSize)*48/255;
                b=(b*(255-q)+255*q+127)/255;g=(g*(255-q)+180*q+127)/255;r=(r*(255-q)+50*q+127)/255;
            }
            pixels[static_cast<std::size_t>(y)*frameSize+x]=b|(g<<8)|(r<<16);
        }
        auto mem=e.memoryStats();std::wstring message=L"Prévia "+std::to_wstring(frameSize)+L" px    |    Zoom "+std::to_wstring(static_cast<int>(view.zoom()*100))+L"%    |    "+std::to_wstring(mem.estimatedBytes()/1048576)+L" MiB em buffers";
        if(!e.selected(Category::Body))message+=L"    |    Selecione uma pasta com assets";
        if(previewLimited)message+=L"    |    Prévia indisponível (limite da seleção)";
        else if(preview)message+=L"    |    Transformação ainda não aplicada";
        else if(surfaceDraft)message+=L"    |    Material ainda não aplicado";
        if(session->dirty())message+=L"    |    Alterações não salvas";
        syncHistory();syncSelection();SetWindowTextW(status,message.c_str());InvalidateRect(canvas,nullptr,FALSE);
    }
    void drawSelection(HDC dc,Rect dest){
        auto mask=session->selection();if(tab!=2||!mask||!mask->pixelCount())return;
        int saved=SaveDC(dc);if(!saved)return;
        IntersectClipRect(dc,dest.x0,dest.y0,dest.x1,dest.y1);
        HPEN pen=CreatePen(PS_DOT,1,RGB(110,205,255));
        if(!pen){RestoreDC(dc,saved);return;}
        SelectObject(dc,pen);SetBkMode(dc,TRANSPARENT);
        std::vector<POINT> vertices;std::vector<DWORD> counts;
        auto flush=[&]{
            if(!counts.empty())PolyPolyline(dc,vertices.data(),counts.data(),static_cast<DWORD>(counts.size()));
            vertices.clear();counts.clear();
        };
        double scale=dest.width()/static_cast<double>(mask->width());
        auto map=[&](int x,int y){return POINT{dest.x0+static_cast<LONG>(std::lround(x*scale)),dest.y0+static_cast<LONG>(std::lround(y*scale))};};
        auto edge=[&](int x0,int y0,int x1,int y1){
            auto a=map(x0,y0),b=map(x1,y1);
            if(a.x==b.x&&a.y==b.y)return;
            vertices.push_back(a);vertices.push_back(b);counts.push_back(2);
            if(counts.size()==8192)flush();
        };
        auto horizontal=[&](FillSpan run,int y,int neighbor){
            auto other=mask->row(neighbor);
            auto it=std::lower_bound(other.begin(),other.end(),run.x0,[](FillSpan a,int x){return a.x1<=x;});
            int start=run.x0;
            for(;it!=other.end()&&it->x0<run.x1;++it){
                if(start<it->x0)edge(start,y,std::min(run.x1,it->x0),y);
                start=std::max(start,it->x1);if(start>=run.x1)return;
            }
            if(start<run.x1)edge(start,y,run.x1,y);
        };
        for(auto run:mask->spans()){
            edge(run.x0,run.y,run.x0,run.y+1);edge(run.x1,run.y,run.x1,run.y+1);
            horizontal(run,run.y,run.y-1);horizontal(run,run.y+1,run.y+1);
        }
        flush();RestoreDC(dc,saved);DeleteObject(pen);
    }
    void drawAssist(HDC dc,Rect view){
        const auto& a=session->drawingAssist();if(tab!=2||!a.showGuides)return;
        int saved=SaveDC(dc);if(!saved)return;
        IntersectClipRect(dc,view.x0,view.y0,view.x1,view.y1);SetBkMode(dc,TRANSPARENT);
        auto line=[&](int x1,int y1,int x2,int y2){MoveToEx(dc,x1,y1,nullptr);LineTo(dc,x2,y2);};
        HPEN grid=CreatePen(PS_DOT,1,RGB(100,145,165)),axes=CreatePen(PS_DASH,1,RGB(235,165,60));
        if(grid&&a.guide==GuideMode::Grid){
            SelectObject(dc,grid);
            float n=static_cast<float>(session->engine().canvasSize()),scale=view.width()/n;
            if(a.gridSpacing*scale>=5)for(float p=a.gridSpacing;p<n;p+=a.gridSpacing){
                int offset=static_cast<int>(std::lround(p*scale));
                line(view.x0+offset,view.y0,view.x0+offset,view.y1);
                line(view.x0,view.y0+offset,view.x1,view.y0+offset);
            }
        }
        if(axes){
            SelectObject(dc,axes);
            if(a.verticalSymmetry){int x=view.x0+static_cast<int>(std::lround(a.axisX*view.width()));line(x,view.y0,x,view.y1);}
            if(a.horizontalSymmetry){int y=view.y0+static_cast<int>(std::lround(a.axisY*view.height()));line(view.x0,y,view.x1,y);}
        }
        RestoreDC(dc,saved);if(grid)DeleteObject(grid);if(axes)DeleteObject(axes);
    }
    bool brushCursorVisible()const{
        return brushCursor.has_value()&&tab==2&&!panning&&session->canPaint()&&session->layerVisible()&&
               session->paintTool()==PaintTool::Freehand;
    }
    void updateBrushCursor(int x,int y){
        if(tab!=2||session->paintTool()!=PaintTool::Freehand)return;
        brushCursor=POINT{static_cast<LONG>(x),static_cast<LONG>(y)};
        TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,canvas,0};TrackMouseEvent(&event);
        InvalidateRect(canvas,nullptr,FALSE);
    }
    void clearBrushCursor(){if(brushCursor){brushCursor.reset();InvalidateRect(canvas,nullptr,FALSE);}}
    void drawBrushCursor(HDC dc,Rect view){
        if(!brushCursorVisible())return;
        const auto p=*brushCursor;
        if(p.x<view.x0||p.x>=view.x1||p.y<view.y0||p.y>=view.y1)return;
        int radius=std::max(1,static_cast<int>(std::lround(session->brush().size*view.width()/session->engine().canvasSize()*.5)));
        int saved=SaveDC(dc);if(!saved)return;
        IntersectClipRect(dc,view.x0,view.y0,view.x1,view.y1);
        SelectObject(dc,GetStockObject(NULL_BRUSH));
        HPEN outer=CreatePen(PS_SOLID,1,RGB(20,20,25)),inner=CreatePen(PS_SOLID,1,RGB(245,245,245));
        if(outer&&inner){
            SelectObject(dc,outer);Ellipse(dc,p.x-radius-1,p.y-radius-1,p.x+radius+2,p.y+radius+2);
            SelectObject(dc,inner);Ellipse(dc,p.x-radius,p.y-radius,p.x+radius+1,p.y+radius+1);
        }
        RestoreDC(dc,saved);if(outer)DeleteObject(outer);if(inner)DeleteObject(inner);
    }
    void paintCanvas(){
        PAINTSTRUCT ps{};HDC dc=BeginPaint(canvas,&ps);
        RECT client{};GetClientRect(canvas,&client);FillRect(dc,&client,bgBrush);
        Rect view=viewport();RECT frame{view.x0-1,view.y0-1,view.x1+1,view.y1+1};
        FrameRect(dc,&frame,static_cast<HBRUSH>(GetStockObject(GRAY_BRUSH)));
        if(frameSize>0&&!pixels.empty()){
            BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=frameSize;
            info.bmiHeader.biHeight=-frameSize;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
            SetStretchBltMode(dc,COLORONCOLOR);
            StretchDIBits(dc,view.x0,view.y0,view.width(),view.height(),0,0,frameSize,frameSize,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        }else{
            SetBkMode(dc,TRANSPARENT);SetTextColor(dc,foreground);
            DrawTextW(dc,L"Selecione a pasta de artes",-1,&frame,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        drawAssist(dc,view);
        auto t=displayedTransform();
        if(!t||!hasTransform(*t))drawSelection(dc,view);
        bool transformGuide=t.has_value();
        if(session->shapeActive()||session->editingSurface()||transformGuide){
            auto path=(session->shapeActive()||session->editingSurface())?session->shapePreview():transformOutline(*session->selection(),*t);
            std::vector<POINT> screen;screen.reserve(path.size());
            double scale=view.width()/static_cast<double>(session->engine().canvasSize());
            for(auto p:path)screen.push_back({view.x0+static_cast<LONG>(std::lround(p.x*scale)),view.y0+static_cast<LONG>(std::lround(p.y*scale))});
            int saved=SaveDC(dc);
            if(saved){
                IntersectClipRect(dc,view.x0,view.y0,view.x1,view.y1);
                HPEN pen=CreatePen(PS_DOT,1,RGB(127,210,255));
                if(pen){
                    SelectObject(dc,pen);SelectObject(dc,GetStockObject(NULL_BRUSH));SetBkMode(dc,TRANSPARENT);
                    if(screen.size()>1){
                        Polyline(dc,screen.data(),static_cast<int>(screen.size()));
                        if(session->paintTool()==PaintTool::Surface&&!transformGuide)for(auto p:{screen.front(),screen.back()})
                            Ellipse(dc,p.x-4,p.y-4,p.x+5,p.y+5);
                    }
                    else if(!screen.empty()){
                        auto p=screen.front();int radius=std::max(3,static_cast<int>(std::lround(session->brush().size*scale*.5)));
                        Ellipse(dc,p.x-radius,p.y-radius,p.x+radius+1,p.y+radius+1);
                    }
                    RestoreDC(dc,saved);DeleteObject(pen);
                }else RestoreDC(dc,saved);
            }
        }
        if(t){
            auto points=transformHandles(*t);
            int saved=SaveDC(dc);
            if(saved&&points.size()==5){
                HPEN pen=CreatePen(PS_SOLID,1,RGB(127,210,255));
                HBRUSH brush=CreateSolidBrush(RGB(36,80,112));
                if(pen&&brush){
                    SelectObject(dc,pen);SelectObject(dc,brush);
                    MoveToEx(dc,(points[0].x+points[1].x)/2,(points[0].y+points[1].y)/2,nullptr);
                    LineTo(dc,points[4].x,points[4].y);
                    for(int i=0;i<4;++i)Rectangle(dc,points[i].x-4,points[i].y-4,points[i].x+5,points[i].y+5);
                    Ellipse(dc,points[4].x-5,points[4].y-5,points[4].x+6,points[4].y+6);
                }
                RestoreDC(dc,saved);if(pen)DeleteObject(pen);if(brush)DeleteObject(brush);
            }else if(saved)RestoreDC(dc,saved);
        }
        drawBrushCursor(dc,view);
        EndPaint(canvas,&ps);
    }
    bool confirm(const wchar_t* message,const wchar_t* caption){
        return !useLocalPrefs||MessageBoxW(window,message,caption,MB_YESNO|MB_ICONWARNING)==IDYES;
    }
    bool discard(){return !session->dirty()||confirm(L"Descartar alterações não salvas?",L"Avatar Studio");}
    void saveProject(){
        auto path=project.empty()?dialogFile(window,true,L"Projeto Avatar (*.avatar)\0*.avatar\0\0",L"avatar"):project;
        if(!path.empty()){session->save(path);resetTransformSettings();syncSurface();project=path;requestFrame();}
    }
    void handleCommand(int id,int notification){
        if(session->strokeActive()){session->cancelStroke();activePen=0;if(GetCapture()==canvas)ReleaseCapture();requestFrame();}
        auto& e=session->engine();
        if(id==CatalogList&&notification==LBN_SELCHANGE){
            int n=static_cast<int>(SendMessageW(control(CatalogList),LB_GETCURSEL,0,0));
            if(n>=0&&n<14){session->setCategory(static_cast<Category>(n+1));sync();requestFrame();}return;
        }
        if(notification==BN_CLICKED){
            if(id>=ColorGroup0&&id<=ColorGroup4){
                for(int i=0;i<paletteFieldCount;++i)if(paletteGroup(i)==id-ColorGroup0){choose(PaletteFieldBox,i);break;}
                syncPalette();return;
            }
            if(id>=ColorCard0&&id<=ColorCardLast){choose(PaletteFieldBox,id-ColorCard0);syncPalette();return;}
            if(id>=Swatch0&&id<=SwatchLast){
                const auto index=static_cast<std::size_t>(id-Swatch0);
                if(index<palettePresets.size()){session->setPaletteColor(currentPaletteField(),palettePresets[index]);sync();requestFrame();}return;
            }
            if(id>=IrisGroup0&&id<=IrisGroupLast){irisGroup=id-IrisGroup0;irisPage=0;refreshIris();return;}
            if(id>=EffectCard0&&id<=EffectCardLast){effectGroup=id-EffectCard0;choose(EffectGroup,effectGroup);layout();sync();requestFrame();return;}
            if(id==PiecePrev||id==PieceNext||id==PieceNone){
                auto c=session->category();int count=static_cast<int>(e.catalog().list(e.mode(),c).size());
                if(count>0){
                    int first=c==Category::Body?1:0,n=e.selected(c),span=count-first+1;
                    if(id==PieceNone&&first==0)n=0;
                    else if(id!=PieceNone)n=first+(std::max(0,n-first)+(id==PieceNext?1:span-1))%span;
                    session->select(n);sync();requestFrame();
                }return;
            }
            if(id==PieceFinish||id==PiecePaint||id==PieceColors||id==PieceEyes){
                clearBrushCursor();session->cancelStroke();resetTransformSettings();
                tab=id==PieceFinish?1:id==PiecePaint?2:id==PieceColors?4:3;
                if(id==PieceFinish){effectGroup=2;choose(EffectGroup,2);}
                if(id==PiecePaint){paintPanel=0;choose(PaintPanel,0);}
                if(id==PieceColors){
                    const int c=static_cast<int>(session->category());
                    const int field=c==1?0:c<=4?1:c==5?2:c==6?3:c==9?4:c==10?19:c==11?22:c==12?7:c>=13?15:0;
                    choose(PaletteFieldBox,field);
                }
                layout();sync();requestFrame();return;
            }
        }
        if(notification==CBN_SELCHANGE){
            if(id==PaintToolBox||id==ModeBox)clearBrushCursor();
            int n=selected(id);if(n<0)return;
            switch(id){
                case PaletteFieldBox:syncPalette();return;
                case PaletteSwatches:
                    if(n>0){auto field=currentPaletteField();
                        if(field==PaletteField::Skin)session->setPaletteColor(field,skinTones()[n-1]);
                        else{wchar_t buf[32]{};SendMessageW(control(PaletteSwatches),CB_GETLBTEXT,n,reinterpret_cast<LPARAM>(buf));session->setPaletteColor(field,parseHexColor(utf8(buf)));}
                        sync();requestFrame();
                    }return;
                case LightPresetBox:
                    if(n>0){e.applyLightPreset(static_cast<LightPreset>(n-1));session->markDirty();choose(LightPresetBox,0);sync();requestFrame();}return;
                case ModeBox:switchMode(n?Mode::WholeBody:Mode::Portrait);sync();break;
                case PaintCategoryBox:case EffectTargetBox:case CategoryBox:session->setCategory(static_cast<Category>(n+1));sync();break;
                case AssetBox:session->select(n+(session->category()==Category::Body?1:0));sync();break;
                case Quality:previewSize=n==0?500:n==1?1000:e.canvasSize();break;
                case ChannelBox:session->setChannel(static_cast<Channel>(n));resetTransformSettings();sync();break;
                case PaintToolBox:
                    session->setPaintTool(static_cast<PaintTool>(n));
                    if(session->paintTool()==PaintTool::Fill)paintPanel=3;
                    else if(session->paintTool()==PaintTool::SelectRectangle||session->paintTool()==PaintTool::MagicWand||session->paintTool()==PaintTool::Lasso)paintPanel=4;
                    else if(session->paintTool()==PaintTool::TransformMove)paintPanel=5;
                    else if(session->paintTool()==PaintTool::Surface){if(paintPanel!=10)paintPanel=9;}
                    else if(paintPanel>=3&&paintPanel!=8)paintPanel=0;
                    resetTransformSettings();choose(PaintPanel,paintPanel);layout();syncPaint();requestFrame();return;
                case MaterialPresetBox:{
                    if(n>0){
                        auto built=builtInSurfacePresets();const auto index=static_cast<std::size_t>(n-1);
                        auto preset=index<built.size()?built[index]:session->customMaterials().at(index-built.size());
                        session->useMaterialPreset(index);setText(MaterialName,wide(preset.name));syncPaint();requestFrame();
                    }
                    syncMaterialRemove();return;
                }
                case SurfaceModeBox:{
                    auto style=session->surfaceStyle();style.mode=static_cast<SurfaceMode>(n);
                    if(style.mode==SurfaceMode::ImagePattern&&!style.image.get()){importSurface();}
                    else session->setSurfaceStyle(style);
                    syncSurface();if(session->editingSurface())requestFrame();return;
                }
                case GuideModeBox:{auto a=session->drawingAssist();a.guide=static_cast<GuideMode>(n);session->setDrawingAssist(a);InvalidateRect(canvas,nullptr,FALSE);return;}
                case PaintPanel:{
                    bool keepMaterial=(n==9||n==10)&&(paintPanel==9||paintPanel==10)&&session->paintTool()==PaintTool::Surface;
                    if(!keepMaterial)session->cancelStroke();
                    paintPanel=n;resetTransformSettings();if(n==5)session->setPaintTool(PaintTool::TransformMove);
                    else if((n==9||n==10)&&session->paintTool()!=PaintTool::Surface)session->setPaintTool(PaintTool::Surface);
                    layout();syncPaint();requestFrame();return;
                }
                case TransformSamplingBox:transformSettings.sampling=n==0?TransformSampling::Bilinear:TransformSampling::Nearest;requestFrame();return;
                case SelectionModeBox:session->setSelectionMode(static_cast<SelectionMode>(n));return;
                case PresetBox:
                    if(static_cast<std::size_t>(n)<brushPresets().size())session->usePreset(brushPresets()[n].id);
                    else if(session->hasImageBrush())session->useImageBrush();
                    else importBrush();
                    syncPaint();return;
                case PressureCurveBox:session->brush().pressureCurve=static_cast<PressureCurve>(n);refreshBrushPreview();return;
                case BrushTextureBox:session->brush().texture=static_cast<BrushTexture>(n);refreshBrushPreview();return;
                case TextureStyle:if(e.selected(session->category())){e.finish(session->category()).textureStyle=n;enableEffects();session->markDirty();}break;
                case EffectGroup:effectGroup=n;layout();return;
                case EyeShapeBox:session->selectEyeShape(n);sync();break;
                case EyeSideBox:eyeSide=n?EyeSide::Right:EyeSide::Left;if(n&&!e.eyes().heterochromia)session->setHeterochromia(true);refreshEyes();requestFrame();return;
                case LineMode:e.effects().lineMode=n;enableEffects();session->markDirty();break;
                case LayerBlend:if(session->canPaint()){session->setLayerBlend(static_cast<Blend>(n+1));enableEffects();}break;
                case LayerTintSwatches:
                    if(n>0&&session->canPaint()&&(session->channel()==Channel::Shadow||session->channel()==Channel::Light)){
                        wchar_t buf[8]{};SendMessageW(control(id),CB_GETLBTEXT,n,reinterpret_cast<LPARAM>(buf));
                        session->setLayerTint(parseHexColor(utf8(buf)));enableEffects();syncPaint();
                    }break;
                default:return;
            }
            requestFrame();return;
        }
        if(notification!=BN_CLICKED)return;
        switch(id){
            case MaterialSave:{
                auto name=utf8(getText(MaterialName));
                const auto& all=session->customMaterials();
                if(std::any_of(all.begin(),all.end(),[&](const auto& p){return p.name==name;})&&
                   MessageBoxW(window,L"Substituir o material personalizado com este nome?",L"Materiais",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
                auto index=session->saveCustomMaterial(std::move(name));
                refreshMaterialList(static_cast<int>(1+builtInSurfacePresets().size()+index));saveLocalMaterialPrefs();return;
            }
            case MaterialRemove:{
                int index=selected(MaterialPresetBox)-1-static_cast<int>(builtInSurfacePresets().size());
                if(index>=0&&MessageBoxW(window,L"Excluir este material da biblioteca? Os projetos não serão alterados.",L"Materiais",MB_YESNO|MB_ICONQUESTION)==IDYES){
                    session->removeCustomMaterial(static_cast<std::size_t>(index));refreshMaterialList();setText(MaterialName,L"");saveLocalMaterialPrefs();
                }return;
            }
            case MaterialPrecise:{
                auto g=session->surfaceGeometry();g.precise=checked(MaterialPrecise);session->setSurfaceGeometry(g);syncMaterialGeometry();requestFrame();return;
            }
            case MaterialSet:{
                auto g=session->surfaceGeometry();g.length=parseDecimal(getText(MaterialLength));g.angle=parseDecimal(getText(MaterialAngle));
                g.precise=checked(MaterialPrecise);session->setSurfaceGeometry(g);syncMaterialGeometry();requestFrame();return;
            }
            case MaterialImport:{
                auto path=dialogFile(window,false,L"Biblioteca Avatar (*.avmaterial)\0*.avmaterial\0\0",L"avmaterial");
                if(path.empty())return;
                if(!session->customMaterials().empty()&&MessageBoxW(window,L"Substituir sua biblioteca personalizada pela importada?",L"Materiais",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
                session->loadMaterialLibrary(path);autoMaterialPrefs=true;refreshMaterialList();setText(MaterialName,L"");saveLocalMaterialPrefs();return;
            }
            case MaterialExport:{
                auto path=dialogFile(window,true,L"Biblioteca Avatar (*.avmaterial)\0*.avmaterial\0\0",L"avmaterial");
                if(!path.empty())session->saveMaterialLibrary(path);return;
            }
            case MaterialEdit:case SurfaceEdit:
                if(session->beginSurfaceEdit()){syncPaint();requestFrame();}else MessageBeep(MB_OK);return;
            case MaterialApply:case SurfaceApply:
                if(!session->applySurfaceEdit())MessageBeep(MB_OK);syncSurface();requestFrame();return;
            case MaterialCancel:case SurfaceCancel:
                session->cancelSurfaceEdit();syncSurface();requestFrame();return;
            case SurfaceColor1:case SurfaceColor2:case SurfaceSwap:case SurfaceImport:{
                if(id==SurfaceImport){importSurface();syncSurface();if(session->editingSurface())requestFrame();return;}
                auto style=session->surfaceStyle();
                if(id==SurfaceSwap)std::swap(style.first,style.second);
                else if(id==SurfaceColor1)colorDialog(window,style.first);
                else colorDialog(window,style.second);
                session->setSurfaceStyle(style);syncSurface();if(session->editingSurface())requestFrame();return;
            }
            case GuideVertical:case GuideHorizontal:case GuideVisible:case GuideReset:{
                auto a=session->drawingAssist();
                if(id==GuideReset)a=DrawingAssist{};
                else if(id==GuideVertical)a.verticalSymmetry=checked(id);
                else if(id==GuideHorizontal)a.horizontalSymmetry=checked(id);
                else a.showGuides=checked(id);
                session->setDrawingAssist(a);syncAssist();InvalidateRect(canvas,nullptr,FALSE);return;
            }
            case ResetView:view.reset();InvalidateRect(canvas,nullptr,FALSE);break;
            case GalleryPrev:--galleryPage;refreshGallery();return;
            case GalleryNext:++galleryPage;refreshGallery();return;
            case Gallery0:case Gallery1:case Gallery2:case Gallery3:case Gallery4:case Gallery5:case Gallery6:case Gallery7:case Gallery8:case Gallery9:case Gallery10:case Gallery11:
                session->select(galleryPage*gallerySize+id-Gallery0+1);sync();break;
            case IrisPrev:--irisPage;refreshIris();return;
            case IrisNext:++irisPage;refreshIris();return;
            case Shape0:case Shape1:case Shape2:case Shape3:case Shape4:
                session->selectEyeShape(id-Shape0+1);sync();break;
            case Iris0:case Iris1:case Iris2:case Iris3:case Iris4:case Iris5:case Iris6:case Iris7:{
                auto index=static_cast<std::size_t>(irisPage*8+id-Iris0);
                const auto ids=visibleIrisIds();
                if(index<ids.size()){session->setEyeStyle(eyeSide,ids[index]);sync();}break;
            }
            case EyeHetero:session->setHeterochromia(checked(id));if(!checked(id))eyeSide=EyeSide::Left;refreshEyes();break;
            case EyeReset:session->resetEyes();eyeSide=EyeSide::Left;sync();break;
            case EyeSuggested:if(auto color=suggestedEyeColor(session->eyeStyle(eyeSide))){session->setEyeColor(eyeSide,*color);sync();}break;
            case EyeColor:{auto value=session->eyeColor(eyeSide);if(colorDialog(window,value)){session->setEyeColor(eyeSide,value);refreshEyes();}break;}
            case FreckleSeed:{auto& f=e.effects();f.seed=f.seed==std::numeric_limits<int>::max()?0:f.seed+1;if(!f.freckles)f.freckles=28;enableEffects();session->markDirty();sync();break;}
            case EyeLine:case LineEyes:e.effects().lineEyes=checked(id);if(e.effects().lineEyes&&e.effects().lineMode==0)e.effects().lineMode=1;enableEffects();session->markDirty();sync();break;
            case LineMouth:e.effects().lineMouth=checked(id);if(e.effects().lineMouth&&e.effects().lineMode==0)e.effects().lineMode=1;enableEffects();session->markDirty();sync();break;
            case ShadowColor:case BlushColor:case LineColor:{
                auto& p=e.palette();auto& value=id==ShadowColor?p.shadowColor:id==BlushColor?p.blushColor:p.lineColor;
                if(colorDialog(window,value)){session->setPaletteColor(id==ShadowColor?PaletteField::Shadow:id==BlushColor?PaletteField::Blush:PaletteField::Line,value);enableEffects();sync();}break;
            }
            case Pressure:session->brush().usePressure=checked(id);refreshBrushPreview();return;
            case QuickEraser:if(tab==2&&session->canPaint()){
                if(session->paintTool()>=PaintTool::Eyedropper)session->setPaintTool(PaintTool::Freehand);
                if(paintPanel>=3){paintPanel=0;choose(PaintPanel,0);layout();}
                session->toggleEraser();syncPaint();
            }return;
            case BrushReset:session->resetBrush();syncPaint();return;
            case AdaptivePreview:adaptivePreview=checked(id);break;
            case SaveBrushPrefs:{
                auto path=dialogFile(window,true,L"Preferências de pincéis (*.avbrush)\0*.avbrush\0\0",L"avbrush");
                if(!path.empty())session->saveBrushPreferences(path);return;
            }
            case LoadBrushPrefs:{
                auto path=dialogFile(window,false,L"Preferências de pincéis (*.avbrush)\0*.avbrush\0\0",L"avbrush");
                if(!path.empty()){session->loadBrushPreferences(path);autoBrushPrefs=true;syncPaint();}return;
            }
            case LayerVisible:if(session->canPaint()){session->setLayerVisible(checked(id));syncPaint();}break;
            case Root:{
                if(!discard())return;auto dir=chooseRoot(window);if(dir.empty())return;
                replaceArtRoot(std::move(dir));return;
            }
            case Open:{
                if(!discard())return;auto path=dialogFile(window,false,L"Projetos Avatar (*.avatar;*.txt)\0*.avatar;*.txt\0\0",L"avatar");
                if(path.empty())return;auto report=session->open(path);project=report.legacy?std::filesystem::path{}:path;
                if(!report.warnings.empty())MessageBoxW(window,wide(report.warnings.front()).c_str(),L"Importação",MB_OK|MB_ICONINFORMATION);
                resetViews();sync();break;
            }
            case Save:saveProject();return;
            case Export:{
                if(!std::filesystem::is_directory(exportFolder)){auto dir=chooseRoot(window,L"Selecione a pasta de exportação");if(dir.empty())return;exportFolder=dir;}
                SYSTEMTIME now{};GetLocalTime(&now);char name[32]{};
                std::snprintf(name,sizeof(name),"%04u%02u%02u_%02u%02u%02u",unsigned(now.wYear),unsigned(now.wMonth),unsigned(now.wDay),unsigned(now.wHour),unsigned(now.wMinute),unsigned(now.wSecond));
                auto pair=session->exportPair(exportFolder,name);lastExport=pair.project;
                std::wstring prefWarning;
                try{saveExportPrefs();}catch(const std::exception&){prefWarning=L"\nNão foi possível memorizar o destino; os arquivos foram exportados.";}
                resetTransformSettings();syncSurface();if(useLocalPrefs)MessageBoxW(window,(L"PNG e projeto salvos em:\n"+pair.png.parent_path().wstring()+L"\n"+pair.png.filename().wstring()+prefWarning).c_str(),L"Exportação",MB_OK|MB_ICONINFORMATION);break;
            }
            case ChooseExportFolder:{auto dir=chooseRoot(window,L"Selecione a pasta de exportação");if(!dir.empty()){exportFolder=dir;saveExportPrefs();}return;}
            case OpenExportFolder:{
                auto dir=checkedExportDirectory(exportFolder);
                if(reinterpret_cast<INT_PTR>(ShellExecuteW(window,L"open",dir.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)throw std::runtime_error("cannot open export directory");
                return;
            }
            case RestoreExport:{
                if(lastExport.empty()||!std::filesystem::exists(lastExport)){MessageBoxW(window,L"Nenhuma exportação encontrada. Use Abrir para escolher um projeto.",L"Restaurar",MB_OK|MB_ICONINFORMATION);return;}
                if(!discard())return;
                auto report=session->open(lastExport);project=report.legacy?std::filesystem::path{}:lastExport;
                resetViews();sync();break;
            }
            case ResetAvatar:
                if(!confirm(L"Reiniciar este catálogo? As pinturas e ajustes atuais serão removidos.",L"Reiniciar"))return;
                session->resetAvatar();view.reset();sync();break;
            case ResetAllEffects:
                if(!confirm(L"Restaurar todos os efeitos e apagar as pinturas do catálogo atual?",L"Restaurar efeitos"))return;
                session->resetEffects();sync();break;
            case ClearTextures:e.removeTextures();session->markDirty();sync();break;
            case PaletteSet:case PalettePicker:{
                auto field=currentPaletteField();auto p=paletteColor(e.state().palette,field);
                if(id==PaletteSet)p=parseHexColor(utf8(getText(PaletteHex)));else if(!colorDialog(window,p))return;
                session->setPaletteColor(field,p);sync();break;
            }
            case BrowLink:e.palette().linkBrows=checked(id);session->markDirty();sync();break;
            case BrowFront:e.setBrowsInFront(checked(id));session->markDirty();sync();break;
            case ClearLayer:
                if(session->canPaint()&&confirm(L"Apagar todos os traços e o histórico deste canal? Os PNGs originais serão preservados.",L"Limpar pintura")){session->clearLayerPainting();syncPaint();}break;
            case LayerTint:{
                auto p=session->layerTint().value_or(session->channel()==Channel::Shadow?Pixel{185,151,198,255}:Pixel{255,241,204,255});
                if(colorDialog(window,p)){session->setLayerTint(p);enableEffects();syncPaint();}break;
            }
            case LayerTintHexSet:
                if(session->canPaint()&&(session->channel()==Channel::Shadow||session->channel()==Channel::Light)){
                    session->setLayerTint(parseHexColor(utf8(getText(LayerTintHex))));enableEffects();syncPaint();
                }break;
            case LayerTintRemove:session->setLayerTint(std::nullopt);syncPaint();break;
            case TabColors:clearBrushCursor();session->cancelStroke();resetTransformSettings();tab=4;layout();sync();break;
            case TabParts:case TabEffects:case TabPaint:case TabEyes:clearBrushCursor();session->cancelStroke();resetTransformSettings();tab=id-TabParts;layout();sync();break;
            case Background:e.setBackground(checked(id));session->markDirty();break;
            case Raw:e.setRawPreview(checked(id));session->markDirty();break;
            case EffectsEnabled:e.setEffectsEnabled(checked(id));e.setRawPreview(false);session->markDirty();sync();break;
            case Random:e.randomize();session->clearSelection();session->markDirty();sync();break;
            case RandomColor:e.randomColors();session->markDirty();sync();break;
            case Color1:case Color2:case Color3:{auto slot=static_cast<unsigned>(id-Color1);auto p=session->color(slot);if(colorDialog(window,p))session->setColor(slot,p);sync();break;}
            case CancelTransform:activePen=0;panning=false;cancelPaint();if(GetCapture()==canvas)ReleaseCapture();return;
            case TransformApply:
                if(session->transformCurrentSelection(transformSettings)){resetTransformSettings();syncSelection();requestFrame();}
                else MessageBeep(MB_OK);
                InvalidateRect(canvas,nullptr,FALSE);return;
            case TransformReset:resetTransformSettings();syncTransform();requestFrame();return;
            case AlphaPanelBtn:session->cancelStroke();resetTransformSettings();paintPanel=7;choose(PaintPanel,7);layout();syncPaint();requestFrame();return;
            case SelectAlpha:
                if(tab==2&&session->selectCurrentAlpha()){syncSelection();requestFrame();}return;
            case SelectFeather:
                if(tab==2&&session->featherCurrentSelection(featherRadius)){syncSelection();requestFrame();}return;
            case CutPaint:case DeletePaint:
                if(tab==2){
                    bool changed=id==CutPaint?session->cutCurrentSelection():session->deleteCurrentSelection();
                    if(changed){resetTransformSettings();syncSelection();requestFrame();}else MessageBeep(MB_OK);
                }
                return;
            case RefinePanelBtn:session->cancelStroke();resetTransformSettings();paintPanel=6;choose(PaintPanel,6);layout();syncPaint();requestFrame();return;
            case SelectGrow:case SelectShrink:case SelectSmooth:
                if(session->refineCurrentSelection(id==SelectGrow?SelectionRefinement::Grow:id==SelectShrink?SelectionRefinement::Shrink:SelectionRefinement::Smooth,refineRadius)){
                    syncSelection();requestFrame();
                }
                return;
            case CopyPaint:
                if(tab==2){if(!session->copyCurrentSelection())MessageBeep(MB_OK);else if(!session->strokeActive()){resetTransformSettings();requestFrame();}syncSelection();}
                return;
            case PastePaint:
                if(tab==2){
                    if(session->pasteClipboard()){
                        resetTransformSettings();session->setPaintTool(PaintTool::TransformMove);
                        paintPanel=5;choose(PaintPanel,5);layout();syncPaint();requestFrame();
                    }else MessageBeep(MB_OK);
                }
                return;
            case SelectAllBtn:session->selectAll();syncSelection();requestFrame();return;
            case InvertSelectionBtn:session->invertCurrentSelection();syncSelection();requestFrame();return;
            case ClearSelectionBtn:session->clearSelection();syncSelection();requestFrame();return;
            case SelectionContiguous:case FillContiguous:session->fillOptions().contiguous=checked(id);check(FillContiguous,checked(id));check(SelectionContiguous,checked(id));return;
            case FillErase:session->fillOptions().erase=checked(id);return;
            case BrushHexSet:session->brush().color=parseHexColor(utf8(getText(BrushHex)));syncPaint();return;
            case FillColor:case BrushColor:{auto p=session->brush().color;if(colorDialog(window,p))session->brush().color=p;syncPaint();return;}
            case Undo:if(session->editingSurface())session->cancelSurfaceEdit();else session->undo();resetTransformSettings();syncSurface();break;
            case Redo:if(!session->editingSurface())session->redo();resetTransformSettings();syncSurface();break;
            case Stamp:importBrush();syncPaint();return;
            default:return;
        }
        requestFrame();
    }
    void handleSlider(HWND sliderWindow){
        int id=GetDlgCtrlID(sliderWindow);int n=slideValue(id);float value=n/100.f;
        auto& e=session->engine();auto& f=e.effects();
        if(id==ColorHue||id==ColorSaturation||id==ColorValue){
            auto color=fromHsv({static_cast<float>(slideValue(ColorHue)),slideValue(ColorSaturation)/100.f,slideValue(ColorValue)/100.f});
            session->setPaletteColor(currentPaletteField(),color);
            setText(PaletteHex,hex(color));
            check(Background,e.state().backgroundOn);check(Raw,e.state().rawPreview);check(EffectsEnabled,e.state().effectsEnabled);check(BrowLink,e.state().palette.linkBrows);
            for(int i=ColorCard0;i<=ColorCardLast;++i)InvalidateRect(control(i),nullptr,TRUE);
            requestFrame();return;
        }
        switch(id){
            case SurfaceAlpha1:case SurfaceAlpha2:case SurfaceOpacity:{
                if(session->strokeActive()){session->cancelStroke();activePen=0;if(GetCapture()==canvas)ReleaseCapture();requestFrame();}
                auto style=session->surfaceStyle();
                if(id==SurfaceAlpha1)style.first.a=static_cast<std::uint8_t>(std::lround(value*255));
                else if(id==SurfaceAlpha2)style.second.a=static_cast<std::uint8_t>(std::lround(value*255));
                else style.opacity=value;
                session->setSurfaceStyle(style);syncSurface();if(session->editingSurface())requestFrame();return;
            }
            case GuideStabilize:case GuideGrid:case GuideAxisX:case GuideAxisY:{
                if(session->strokeActive()){session->cancelStroke();activePen=0;if(GetCapture()==canvas)ReleaseCapture();requestFrame();}
                auto a=session->drawingAssist();
                if(id==GuideStabilize)a.stabilization=n;
                else if(id==GuideGrid)a.gridSpacing=static_cast<float>(n+4);
                else if(id==GuideAxisX)a.axisX=value;else a.axisY=value;
                session->setDrawingAssist(a);InvalidateRect(canvas,nullptr,FALSE);return;
            }
            case Strength:f.strength=value;break;case Cel:f.cel=value;break;case Gloss:f.gloss=value;break;
            case Cast:f.castStrength=value;break;case Angle:f.angle=static_cast<float>(n);if(f.strength==0){f.strength=.65f;slide(Strength,65);}break;
            case Volume:f.volume=value;if(f.strength==0){f.strength=.65f;slide(Strength,65);}break;case Blush:f.blush=value;break;
            case Elevation:f.elevation=static_cast<float>(n+15);if(f.strength==0){f.strength=.65f;slide(Strength,65);}break;
            case Warmth:f.warmth=value-1;break;
            case Spread:f.spread=(n+20)/1000.f;if(f.blush==0){f.blush=.65f;slide(Blush,65);}break;
            case Freckles:f.freckles=n;break;
            case FreckleOpacity:f.freckleOpacity=value;if(!f.freckles){f.freckles=28;slide(Freckles,28);}break;
            case FreckleSize:f.freckleSize=(n+25)/100.f;if(!f.freckles){f.freckles=28;slide(Freckles,28);}break;
            case LineTolerance:f.lineTolerance=(n+2)/100.f;if(!f.lineMode){f.lineMode=1;choose(LineMode,1);}break;
            case EyePupil:session->setEyePupil((n+15)/100.f);check(Raw,false);refreshIris();break;
            case EyeShine:session->setEyeShine(value);check(Raw,false);refreshIris();break;
            case TextureScale:if(e.selected(session->category()))e.finish(session->category()).textureScale=(n+70)/100.f;break;
            case FinishShadow:if(e.selected(session->category()))e.finish(session->category()).shadow=value;break;
            case FinishRim:if(e.selected(session->category()))e.finish(session->category()).rim=value;break;
            case FinishLine:
                if(e.selected(session->category())){
                    e.finish(session->category()).line=value;
                    if(value>.5f){
                        if(!f.lineMode){f.lineMode=1;choose(LineMode,1);}
                        if(session->category()==Category::Eyes){f.lineEyes=true;check(LineEyes,true);check(EyeLine,true);}
                        if(session->category()==Category::Mouth){f.lineMouth=true;check(LineMouth,true);}
                    }
                    enableEffects();
                }break;
            case TextureAmount:if(e.selected(session->category()))e.finish(session->category()).textureAmount=value;break;
            case TransformAngle:transformSettings.angle=static_cast<float>(n-180);syncTransform();requestFrame();return;
            case TransformScaleX:transformSettings.scaleX=(n+10)/100.f;syncTransform();requestFrame();return;
            case TransformScaleY:transformSettings.scaleY=(n+10)/100.f;syncTransform();requestFrame();return;
            case FeatherRadius:featherRadius=n+1;setText(FeatherRadiusInfo,L"Raio: "+std::to_wstring(featherRadius)+L" px");return;
            case RefineRadius:refineRadius=n+1;setText(RefineRadiusInfo,L"Raio: "+std::to_wstring(refineRadius)+L" px");return;
            case SelectionTolerance:case FillTolerance:session->fillOptions().tolerance=n;slide(FillTolerance,n);slide(SelectionTolerance,n);return;
            case FillOpacity:session->fillOptions().opacity=value;return;
            case BrushSize:session->brush().size=static_cast<float>(std::max(1,n));refreshBrushPreview();InvalidateRect(canvas,nullptr,FALSE);return;
            case BrushFlow:session->brush().flow=value;refreshBrushPreview();return;
            case BrushSoftness:session->brush().softness=value;refreshBrushPreview();return;
            case BrushRotation:session->brush().rotation=static_cast<float>(n);refreshBrushPreview();return;
            case BrushSpacing:session->brush().spacing=(n+2)/100.f;refreshBrushPreview();return;
            case BrushAspect:session->brush().aspect=(n+10)/100.f;refreshBrushPreview();return;
            case SizePressure:session->brush().sizePressure=value;refreshBrushPreview();return;
            case FlowPressure:session->brush().flowPressure=value;refreshBrushPreview();return;
            case BrushTextureAmount:session->brush().textureAmount=value;refreshBrushPreview();return;
            case LayerBlur:if(session->canPaint()){session->setLayerBlur(value);enableEffects();}break;
            case LayerOpacity:if(session->canPaint()){session->setLayerOpacity(value);enableEffects();}break;
            default:return;
        }
        if(id==Strength||id==Cel||id==Gloss||id==Cast||id==Angle||id==Volume||id==Blush||id==Elevation||id==Warmth||id==Spread||id==Freckles||id==FreckleOpacity||id==FreckleSize||id==LineTolerance||id==TextureScale||id==FinishShadow||id==FinishRim||id==FinishLine||id==TextureAmount)enableEffects();
        session->markDirty();requestFrame();
    }
    void error(const std::exception& e){if(!useLocalPrefs){testError=e.what();return;}MessageBoxW(window,wide(e.what()).c_str(),L"Avatar Studio",MB_OK|MB_ICONERROR);}
};

LRESULT CALLBACK PanelProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    try{
        switch(msg){
            case WM_COMMAND:case WM_HSCROLL:case WM_DRAWITEM:case WM_CTLCOLORSTATIC:case WM_CTLCOLORLISTBOX:
                return SendMessageW(app->window,msg,wp,lp);
            case WM_VSCROLL:app->panelScroll(wp);return 0;
            case WM_MOUSEWHEEL:
                if(hwnd==app->catalogHost)return DefWindowProcW(hwnd,msg,wp,lp);
                if(app->wheelOverPanel(lp)){app->panelWheel(GET_WHEEL_DELTA_WPARAM(wp));return 0;}
                return SendMessageW(app->window,msg,wp,lp);
            case WM_ERASEBKGND:{RECT r{};GetClientRect(hwnd,&r);FillRect(reinterpret_cast<HDC>(wp),&r,app->panelBrush);return 1;}
            default:break;
        }
    }catch(const std::exception& e){app->error(e);}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
LRESULT CALLBACK CanvasProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    try{
        switch(msg){
            case WM_PAINT:app->paintCanvas();return 0;
            case WM_ERASEBKGND:return 1;
            case WM_MOUSEWHEEL:{
                if(app->wheelOverPanel(lp)){app->panelWheel(GET_WHEEL_DELTA_WPARAM(wp));return 0;}
                if(app->session->strokeActive()||app->panning)return 0;
                POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&p);
                app->view.zoomAt(p.x,p.y,std::pow(1.2,GET_WHEEL_DELTA_WPARAM(wp)/120.0));
                InvalidateRect(hwnd,nullptr,FALSE);app->requestFrame();return 0;
            }
            case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{
                const UINT32 id=GET_POINTERID_WPARAM(wp);
                POINTER_INPUT_TYPE type{};
                if(!GetPointerType(id,&type)||type!=PT_PEN){
                    if(msg==WM_POINTERUP&&id==app->activePen){
                        app->finishPaint();app->activePen=0;app->requestFrame();return 0;
                    }
                    break;
                }
                if(app->panning)return 0;
                POINTER_PEN_INFO pen{};
                if(!GetPointerPenInfo(id,&pen)){
                    if(msg==WM_POINTERUP&&id==app->activePen){app->finishPaint();app->activePen=0;app->requestFrame();}
                    return 0;
                }
                auto sample=[&](const POINTER_PEN_INFO& entry){
                    POINT p=entry.pointerInfo.ptPixelLocation;ScreenToClient(hwnd,&p);
                    float pressure=(entry.penMask&PEN_MASK_PRESSURE)?std::clamp(entry.pressure/1024.f,0.f,1.f):1.f;
                    return CanvasSample{static_cast<int>(p.x),static_cast<int>(p.y),pressure};
                };
                auto cursor=sample(pen);app->updateBrushCursor(cursor.x,cursor.y);
                if(msg==WM_POINTERDOWN&&app->tab==2&&!app->activePen){
                    SetFocus(hwnd);auto p=sample(pen);
                    if(app->beginPaint(p.x,p.y,p.pressure)){app->activePen=id;app->inputFrame();}
                }else if(id==app->activePen){
                    if(pen.pointerInfo.pointerFlags&POINTER_FLAG_CANCELED){
                        app->cancelPaint();app->activePen=0;
                    }else{
                        // Windows returns newest first. Process only actual contact, in chronological order.
                        std::array<POINTER_PEN_INFO,256> history{};
                        UINT32 count=static_cast<UINT32>(history.size());
                        std::array<CanvasSample,256> samples{};std::size_t used=0;
                        if(GetPointerPenInfoHistory(id,&count,history.data())){
                            auto available=std::min<std::size_t>(count,history.size());
                            while(available){
                                const auto& entry=history[--available];
                                if(entry.pointerInfo.pointerFlags&POINTER_FLAG_INCONTACT)samples[used++]=sample(entry);
                            }
                        }else if(pen.pointerInfo.pointerFlags&POINTER_FLAG_INCONTACT)samples[used++]=sample(pen);
                        if(used)app->session->appendStroke(app->viewport(),std::span<const CanvasSample>(samples.data(),used));
                        if(msg==WM_POINTERUP){
                            // Geometry follows the release point; freehand consumes only contact samples.
                            if(app->session->shapeActive()){auto p=sample(pen);app->session->appendStroke(app->viewport(),p.x,p.y,p.pressure);}
                            app->finishPaint();app->activePen=0;
                        }
                    }
                    app->inputFrame();
                }
                return 0;
            }
            case WM_POINTERCAPTURECHANGED:
                if(GET_POINTERID_WPARAM(wp)==app->activePen){app->activePen=0;app->cancelPaint();}
                return 0;
            case WM_POINTERLEAVE:case WM_MOUSELEAVE:app->clearBrushCursor();return 0;
            case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:case WM_LBUTTONDOWN:{
                if(app->activePen)return 0;
                SetFocus(hwnd);
                if(msg==WM_RBUTTONDOWN||msg==WM_MBUTTONDOWN||(GetKeyState(VK_SPACE)&0x8000)){
                    if(app->session->strokeActive())return 0;
                    app->panning=true;app->clearBrushCursor();app->panWithLeft=msg==WM_LBUTTONDOWN;
                    app->panX=GET_X_LPARAM(lp);app->panY=GET_Y_LPARAM(lp);SetCapture(hwnd);
                    return 0;
                }
                if(app->beginPaint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp))){
                    SetCapture(hwnd);app->inputFrame();
                }return 0;
            }
            case WM_MOUSEMOVE:
                if(app->activePen)return 0;
                if(!app->panning)app->updateBrushCursor(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
                if(app->panning){
                    int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
                    app->view.panBy(x-app->panX,y-app->panY);app->panX=x;app->panY=y;
                    InvalidateRect(hwnd,nullptr,FALSE);
                }else if(app->session->strokeActive()){app->session->appendStroke(app->viewport(),GET_X_LPARAM(lp),GET_Y_LPARAM(lp));app->inputFrame();}
                return 0;
            case WM_RBUTTONUP:case WM_MBUTTONUP:case WM_LBUTTONUP:
                if(app->activePen)return 0;
                if(app->panning&&app->panWithLeft==(msg==WM_LBUTTONUP)){app->panning=false;ReleaseCapture();return 0;}
                if(msg==WM_LBUTTONUP&&app->session->strokeActive()){app->session->appendStroke(app->viewport(),GET_X_LPARAM(lp),GET_Y_LPARAM(lp));app->finishPaint();ReleaseCapture();app->requestFrame();}return 0;
            case WM_KEYDOWN:
                if(wp==VK_ESCAPE){app->activePen=0;app->panning=false;app->cancelPaint();if(GetCapture()==hwnd)ReleaseCapture();app->requestFrame();return 0;}
                break;
            case WM_CAPTURECHANGED:app->panning=false;if(!app->activePen&&app->session->strokeActive())app->cancelPaint();app->requestFrame();return 0;
            default:break;
        }
    }catch(const std::exception& e){app->activePen=0;app->session->cancelStroke();if(GetCapture()==hwnd)ReleaseCapture();app->error(e);app->requestFrame();}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
LRESULT CALLBACK MainProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    try{
        switch(msg){
            case WM_CREATE:app->window=hwnd;app->build();return 0;
            case WM_SIZE:if(app->canvas)app->layout();return 0;
            case WM_GETMINMAXINFO:{auto* mm=reinterpret_cast<MINMAXINFO*>(lp);mm->ptMinTrackSize={660,440};return 0;}
            case WM_MOUSEWHEEL:{
                if(app->wheelOverPanel(lp)){app->panelWheel(GET_WHEEL_DELTA_WPARAM(wp));return 0;}
                RECT r{};GetWindowRect(app->canvas,&r);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                if(PtInRect(&r,p))return SendMessageW(app->canvas,msg,wp,lp);
                break;
            }
            case WM_COMMAND:app->handleCommand(LOWORD(wp),lp==0&&HIWORD(wp)==1?BN_CLICKED:HIWORD(wp));return 0;
            case WM_DRAWITEM:if(lp&&app->drawGallery(*reinterpret_cast<DRAWITEMSTRUCT*>(lp)))return TRUE;break;
            case WM_HSCROLL:if(lp)app->handleSlider(reinterpret_cast<HWND>(lp));return 0;
            case WM_TIMER:if(wp==1){app->render();return 0;}break;
            case WM_CTLCOLORLISTBOX:case WM_CTLCOLORSTATIC:{auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,foreground);SetBkColor(dc,panel);return reinterpret_cast<LRESULT>(app->panelBrush);}
            case WM_ERASEBKGND:{
                auto dc=reinterpret_cast<HDC>(wp);RECT r{};GetClientRect(hwnd,&r);FillRect(dc,&r,app->panelBrush);return 1;
            }
            case WM_CLOSE:
                app->session->endStroke();
                if(app->discard()){
                    try{app->saveLocalBrushPrefs();}catch(const std::exception& e){app->error(e);}
                    try{app->saveLocalMaterialPrefs();}catch(const std::exception& e){app->error(e);}
                    app->closing=true;DestroyWindow(hwnd);
                }return 0;
            case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
            default:break;
        }
    }catch(const std::exception& e){
        // In particular, never let DefWindowProc close the document after
        // a failed stroke commit or failed save/preferences operation.
        if(msg==WM_COMMAND){
            const int id=LOWORD(wp);
            if(id==ModeBox||id==AssetBox||id==EyeShapeBox||id==PiecePrev||id==PieceNext||id==PieceNone||(id>=Gallery0&&id<=Gallery11)||(id>=Shape0&&id<=Shape4)||(id>=Iris0&&id<=Iris7))
                try{app->sync();app->requestFrame();}catch(const std::exception&){}
        }
        app->error(e);
        if(msg==WM_CREATE)return -1;
        if(msg==WM_CLOSE||msg==WM_COMMAND||msg==WM_TIMER||msg==WM_HSCROLL)return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void checkUi(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
void smokeControls(App& app){
    auto click=[&](int id){SendMessageW(GetParent(app.control(id)),WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(app.control(id)));checkUi(app.testError.empty(),app.testError.c_str());};
    auto combo=[&](int id,int index){app.choose(id,index);SendMessageW(GetParent(app.control(id)),WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),reinterpret_cast<LPARAM>(app.control(id)));checkUi(app.testError.empty(),app.testError.c_str());};
    checkUi(app.canvas&&app.control(TabColors)&&app.control(ClearLayer),"native controls not constructed");
    int canvasSize=app.session->engine().canvasSize();
    app.render();checkUi(app.frameSize==std::min(canvasSize,500)&&!app.pixels.empty(),"initial render failed");
    click(TabColors);checkUi(app.tab==4,"color tab disconnected");
    click(ColorGroup0+2);click(ColorCard0+4);click(Swatch0);
    checkUi(app.currentPaletteField()==PaletteField::Outfit1&&app.session->engine().state().palette.outfit.primary==Pixel(242,198,168,255),"visual palette disconnected");
    app.slide(ColorHue,120);app.slide(ColorSaturation,100);app.slide(ColorValue,100);
    SendMessageW(app.panelHost,WM_HSCROLL,MAKEWPARAM(TB_ENDTRACK,0),reinterpret_cast<LPARAM>(app.control(ColorValue)));
    checkUi(app.session->engine().state().palette.outfit.primary==Pixel(0,255,0,255),"HSV color controls disconnected");
    SendMessageW(app.control(CatalogList),LB_SETCURSEL,8,0);
    SendMessageW(app.catalogHost,WM_COMMAND,MAKEWPARAM(CatalogList,LBN_SELCHANGE),reinterpret_cast<LPARAM>(app.control(CatalogList)));
    checkUi(app.session->category()==Category::Outfit,"visual catalogue disconnected");
    click(TabParts);click(PieceFinish);checkUi(app.tab==1&&app.effectGroup==2,"piece finish shortcut disconnected");
    click(TabParts);click(PiecePaint);checkUi(app.tab==2&&app.paintPanel==0,"piece paint shortcut disconnected");
    click(TabColors);
    combo(PaletteFieldBox,static_cast<int>(PaletteField::Background));
    app.setText(PaletteHex,L"#112233");click(PaletteSet);
    checkUi(app.session->engine().state().palette.background==Pixel(17,34,51,255)&&app.session->engine().state().backgroundOn,"HEX control disconnected");
    click(TabEffects);combo(LightPresetBox,3);checkUi(app.session->engine().state().effects.cel==.85f,"light preset disconnected");
    combo(EffectGroup,2);combo(EffectTargetBox,8);combo(TextureStyle,2);
    checkUi(app.session->engine().finish(Category::Outfit).textureStyle==2,"texture control disconnected");
    click(ClearTextures);checkUi(app.session->engine().finish(Category::Outfit).textureStyle==0,"clear textures disconnected");
    click(TabEyes);checkUi(app.tab==3,"eyes tab disconnected");
    click(IrisGroup0+4);checkUi(app.visibleIrisIds().size()==9&&app.visibleIrisIds().front()==30,"legacy iris group disconnected");
    click(IrisGroup0);checkUi(app.visibleIrisIds().size()==38,"all iris styles unavailable");
    click(TabPaint);combo(PaintCategoryBox,8);combo(ChannelBox,2);
    for(int i=0;i<11;++i){combo(PaintPanel,i);checkUi(app.paintPanel==i,"paint panel disconnected");}
    combo(PaintToolBox,0);combo(PaintPanel,0);
    // Verify the original controls remain reachable below the fold, even in a small desktop window.
    SetWindowPos(app.window,nullptr,0,0,800,540,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    app.layout();
    checkUi(app.scrollLimit>0,"small-window panel should scroll");
    SendMessageW(app.panelHost,WM_VSCROLL,MAKEWPARAM(SB_BOTTOM,0),0);
    checkUi(app.scrollY==app.scrollLimit,"scrollbar did not reach bottom");
    RECT undo{},body{};GetWindowRect(app.control(Undo),&undo);GetClientRect(app.panelHost,&body);
    MapWindowPoints(app.panelHost,nullptr,reinterpret_cast<POINT*>(&body),2);
    checkUi(undo.top>=body.top&&undo.bottom<=body.bottom,"undo not reachable by scrolling");
    SendMessageW(app.panelHost,WM_VSCROLL,MAKEWPARAM(SB_TOP,0),0);
    checkUi(app.scrollY==0,"scrollbar did not reach top");
    // Trackbars are children of the scroll panel; notifications must reach the same engine.
    app.slide(BrushSize,30);
    SendMessageW(app.panelHost,WM_HSCROLL,MAKEWPARAM(TB_ENDTRACK,0),reinterpret_cast<LPARAM>(app.control(BrushSize)));
    checkUi(app.session->brush().size==30,"scroll panel slider disconnected");
    app.setText(BrushHex,L"#553311");click(BrushHexSet);
    checkUi(app.session->brush().color==Pixel(85,51,17,255),"brush HEX disconnected");
    const auto rect=app.viewport();int x=(rect.x0+rect.x1)/2,y=(rect.y0+rect.y1)/2;
    SendMessageW(app.canvas,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageW(app.canvas,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+10,y));
    SendMessageW(app.canvas,WM_LBUTTONUP,0,MAKELPARAM(x+10,y));
    checkUi(app.testError.empty(),app.testError.c_str());
    checkUi(app.session->canUndo(),"mouse painting disconnected");
    click(Undo);checkUi(app.session->canRedo(),"undo disconnected");click(Redo);checkUi(app.session->canUndo(),"redo disconnected");
    app.render();checkUi(app.frameSize==std::min(canvasSize,500),"render after painting failed");
    combo(Quality,2);app.render();
    checkUi(app.frameSize==canvasSize&&app.pixels.size()==static_cast<std::size_t>(canvasSize)*canvasSize,"native-resolution preview failed");
    click(TabParts);combo(ModeBox,1);checkUi(app.session->engine().mode()==Mode::WholeBody,"mode switch disconnected");
    combo(ModeBox,0);
    auto result=app.session->exportPair(app.root,"smoke");
    checkUi(std::filesystem::exists(result.png)&&std::filesystem::exists(result.project),"export failed");
    auto exported=loadPng(result.png);checkUi(exported.width()==canvasSize&&exported.height()==canvasSize,"export dimensions wrong");
    auto before=app.session->engine().render();app.session->open(result.project);
    checkUi(app.session->engine().render().pixels()==before.pixels(),"project round trip failed");
}

// The original Lua commands are exercised via the Win32 event routes, not
// just calls to the underlying paint/composition APIs.
void smokeLegacyControls(App& app){
    auto click=[&](int id){
        auto control=app.control(id);
        SendMessageW(control?GetParent(control):app.window,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),reinterpret_cast<LPARAM>(control));
        checkUi(app.testError.empty(),app.testError.c_str());
    };
    auto combo=[&](int id,int n){
        app.choose(id,n);SendMessageW(GetParent(app.control(id)),WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),reinterpret_cast<LPARAM>(app.control(id)));
        checkUi(app.testError.empty(),app.testError.c_str());
    };
    auto slider=[&](int id,int n){
        app.slide(id,n);SendMessageW(app.panelHost,WM_HSCROLL,MAKEWPARAM(TB_ENDTRACK,0),reinterpret_cast<LPARAM>(app.control(id)));
        checkUi(app.testError.empty(),app.testError.c_str());
    };
    auto& e=app.session->engine();
    // Fourteen categories, both catalogues, exclusion rules, per-mode view.
    for(int mode=0;mode<2;++mode){
        click(TabParts);combo(ModeBox,mode);
        for(int cat=0;cat<14;++cat){
            combo(CategoryBox,cat);combo(AssetBox,cat==0?0:1);
            checkUi(e.selected(static_cast<Category>(cat+1))==1,"legacy category selector disconnected");
        }
        combo(CategoryBox,3);combo(AssetBox,1);
        checkUi(!e.selected(Category::BackHair)&&!e.selected(Category::FrontHair),"complete hair exclusivity failed");
        combo(CategoryBox,8);combo(AssetBox,1);
        checkUi(!e.selected(Category::Upper)&&!e.selected(Category::Lower),"complete outfit exclusivity failed");
        app.view.zoomAt(100,100,mode==0?.5:2.0);app.view.panBy(12,7);
    }
    combo(ModeBox,0);checkUi(app.view.zoom()==.5,"portrait zoom not restored");
    combo(ModeBox,1);checkUi(app.view.zoom()==2,"whole-body zoom not restored");
    combo(ModeBox,0);click(ResetView);checkUi(app.view.zoom()==1,"reset view disconnected");
    // Every legacy colour key, the original palettes and brow switches.
    click(TabColors);
    for(int n=0;n<paletteFieldCount;++n){
        combo(PaletteFieldBox,n);app.setText(PaletteHex,hex(Pixel{static_cast<std::uint8_t>(n+20),63,84,255}));click(PaletteSet);
        checkUi(paletteColor(e.state().palette,static_cast<PaletteField>(n))==Pixel(static_cast<std::uint8_t>(n+20),63,84,255),"legacy palette field disconnected");
    }
    combo(PaletteFieldBox,static_cast<int>(PaletteField::Skin));combo(PaletteSwatches,18);
    checkUi(e.state().palette.skin==skinTones()[17],"skin palette disconnected");
    combo(PaletteFieldBox,static_cast<int>(PaletteField::Iris));combo(PaletteSwatches,1);
    checkUi(e.state().palette.iris==Pixel(123,77,56,255),"iris palette disconnected");
    combo(PaletteFieldBox,static_cast<int>(PaletteField::Shadow));combo(PaletteSwatches,2);
    checkUi(e.state().palette.shadowColor==Pixel(156,170,198,255),"shadow palette disconnected");
    combo(PaletteFieldBox,static_cast<int>(PaletteField::Line));combo(PaletteSwatches,1);
    checkUi(e.state().palette.lineColor==Pixel(22,20,28,255),"line palette disconnected");
    app.check(BrowLink,true);click(BrowLink);app.check(BrowFront,false);click(BrowFront);
    checkUi(e.state().palette.linkBrows&&!e.state().browsInFront,"brow controls disconnected");
    click(TabParts);auto before=e.state();click(RandomColor);
    checkUi(e.state().selected==before.selected&&e.state().palette.skin==before.palette.skin,"palette randomizer changed pieces or skin");
    click(Random);checkUi(e.selected(Category::Body)>0,"avatar randomizer disconnected");
    // Eyes: shapes, independent target, exact suggested colour and reset.
    click(TabEyes);combo(EyeShapeBox,1);combo(EyeSideBox,1);
    checkUi(e.state().eyes.heterochromia,"right eye did not activate independent editing");
    for(int i=0;i<3;++i)click(IrisNext);click(Iris5);
    checkUi(e.state().eyes.rightStyle==30&&e.selected(Category::Eyes)==4,"iris selection or opening shape failed");
    click(TabColors);combo(PaletteFieldBox,static_cast<int>(PaletteField::IrisRight));app.setText(PaletteHex,L"#123456");click(PaletteSet);
    click(TabEyes);click(EyeSuggested);
    checkUi(e.state().palette.irisRight==*suggestedEyeColor(30),"suggested eye colour disconnected");
    click(TabParts);app.check(Raw,true);click(Raw);click(TabEyes);slider(EyePupil,40);
    checkUi(!e.state().rawPreview&&std::abs(e.state().eyes.pupil-.55f)<.001f,"pupil adjustment failed");
    slider(EyeShine,34);checkUi(std::abs(e.state().eyes.shine-.34f)<.001f,"eye shine disconnected");
    click(EyeReset);checkUi(e.state().eyes==EyeSettings{}&&app.eyeSide==EyeSide::Left,"eye reset disconnected");
    // Presets, automatic activation of light/rubor/freckle/contour.
    click(TabEffects);combo(EffectGroup,0);combo(LightPresetBox,1);slider(Angle,220);
    checkUi(e.state().effects.strength==.65f&&e.state().effects.angle==220,"light direction did not activate light");
    combo(LightPresetBox,1);slider(Elevation,25);
    checkUi(e.state().effects.strength==.65f&&e.state().effects.elevation==40,"cast distance disconnected");
    combo(LightPresetBox,1);slider(Volume,60);
    checkUi(e.state().effects.strength==.65f&&e.state().effects.volume==.60f,"volume did not activate light");
    combo(LightPresetBox,2);checkUi(e.state().effects.castStrength==.40f,"soft preset disconnected");
    combo(LightPresetBox,3);checkUi(e.state().effects.cel==.85f,"cartoon preset disconnected");
    combo(LightPresetBox,4);checkUi(e.state().effects.angle==220&&e.state().effects.strength==1,"dramatic preset disconnected");
    combo(EffectGroup,1);slider(Blush,0);slider(Spread,50);
    checkUi(e.state().effects.blush==.65f&&std::abs(e.state().effects.spread-.07f)<.001f,"blush spread did not enable blush");
    slider(Freckles,0);slider(FreckleOpacity,72);
    checkUi(e.state().effects.freckles==28&&e.state().effects.freckleOpacity==.72f,"freckle opacity did not enable freckles");
    slider(Freckles,0);slider(FreckleSize,100);
    checkUi(e.state().effects.freckles==28,"freckle size did not enable freckles");
    auto seed=e.state().effects.seed;click(FreckleSeed);checkUi(e.state().effects.seed==seed+1,"freckle seed disconnected");
    combo(EffectGroup,3);combo(LineMode,0);slider(LineTolerance,15);
    checkUi(e.state().effects.lineMode==1,"contour tolerance did not enable contour");
    combo(EffectGroup,2);combo(EffectTargetBox,4);slider(FinishLine,0);slider(FinishLine,100);
    checkUi(e.state().effects.lineEyes&&e.finish(Category::Eyes).line==1,"eye layer contour disconnected");
    combo(EffectTargetBox,6);slider(FinishLine,100);checkUi(e.state().effects.lineMouth,"mouth layer contour disconnected");
    click(TabParts);combo(CategoryBox,8);combo(AssetBox,1);
    click(TabEffects);combo(EffectGroup,2);combo(EffectTargetBox,8);combo(TextureStyle,6);
    slider(TextureAmount,64);slider(TextureScale,120);slider(FinishShadow,57);slider(FinishRim,31);
    auto finish=e.finish(Category::Outfit);
    checkUi(finish.textureStyle==6&&finish.textureAmount==.64f&&std::abs(finish.textureScale-1.9f)<.001f&&finish.shadow==.57f&&finish.rim==.31f,"piece finish controls disconnected");
    click(ClearTextures);checkUi(e.finish(Category::Outfit).textureStyle==0,"legacy clear textures disconnected");
    // Manual mask colour, both legacy channels, all six blend modes and actual mouse stroke.
    click(TabPaint);combo(PaintCategoryBox,8);combo(PaintToolBox,0);combo(ChannelBox,2);combo(PaintPanel,2);
    app.setText(LayerTintHex,L"#778899");click(LayerTintHexSet);
    checkUi(app.session->layerTint()==Pixel(119,136,153,255),"channel HEX disconnected");
    combo(LayerTintSwatches,3);checkUi(app.session->layerTint()==Pixel(143,157,192,255),"channel swatches disconnected");
    slider(LayerOpacity,75);slider(LayerBlur,15);
    checkUi(app.session->layerOpacity()==.75f&&app.session->layerBlur()==.15f,"legacy channel opacity/blur disconnected");
    for(int n=0;n<6;++n){combo(LayerBlend,n);checkUi(static_cast<int>(app.session->layerBlend())==n+1,"legacy blend disconnected");}
    combo(ChannelBox,3);combo(LayerTintSwatches,5);checkUi(app.session->layerTint()==Pixel(255,241,204,255),"light channel disconnected");
    combo(ChannelBox,2);checkUi(app.session->layerTint()==Pixel(143,157,192,255),"independent channel colour lost");
    combo(PaintPanel,0);slider(BrushSize,24);slider(BrushFlow,77);slider(BrushSoftness,45);
    click(QuickEraser);checkUi(app.session->brush().erase,"eraser disconnected");click(QuickEraser);
    auto rect=app.viewport();int x=(rect.x0+rect.x1)/2,y=(rect.y0+rect.y1)/2;
    SendMessageW(app.canvas,WM_MOUSEMOVE,0,MAKELPARAM(x,y));checkUi(app.brushCursorVisible(),"brush cursor disconnected");
    SendMessageW(app.canvas,WM_MOUSELEAVE,0,0);checkUi(!app.brushCursorVisible(),"brush cursor not cleared");
    SendMessageW(app.canvas,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageW(app.canvas,WM_LBUTTONUP,0,MAKELPARAM(x,y));
    checkUi(app.testError.empty()&&app.session->canUndo(),"legacy manual stroke failed");click(Undo);checkUi(app.session->canRedo(),"legacy undo failed");click(Redo);
    click(TabParts);app.check(EffectsEnabled,false);click(EffectsEnabled);
    checkUi(!e.state().effectsEnabled,"effects comparison disconnected");
    app.check(EffectsEnabled,true);click(EffectsEnabled);
    checkUi(e.state().effectsEnabled,"effects restore disconnected");
    auto exportedFrame=e.render();
    click(Export);checkUi(std::filesystem::is_regular_file(app.lastExport),"export command failed");
    auto png=app.lastExport;png.replace_extension(".png");
    checkUi(loadPng(png).pixels()==exportedFrame.pixels(),"export command pixels differ");
    click(TabPaint);combo(PaintPanel,2);click(ClearLayer);
    checkUi(!app.session->canUndo()&&!app.session->canRedo(),"clear manual painting disconnected");
    click(ResetAllEffects);checkUi(e.state().effects==Effects{}&&!e.editedPiece(Category::Outfit),"reset effects disconnected");
    app.project=app.root/"native-save.avatar";click(Save);checkUi(std::filesystem::is_regular_file(app.project),"save command failed");
    click(RestoreExport);checkUi(e.render().pixels()==exportedFrame.pixels(),"restore last export command failed");
    click(TabParts);combo(ModeBox,1);auto other=e.state();combo(ModeBox,0);click(ResetAvatar);
    checkUi(e.state().palette==Palette{},"reset avatar disconnected");
    combo(ModeBox,1);checkUi(e.state()==other,"reset changed other catalogue");
}

void smokeEmpty(App& app,const std::filesystem::path& fixture){
    app.render();
    checkUi(!app.session->engine().selected(Category::Body)&&!IsWindowEnabled(app.control(Export)),
            "empty catalog must disable export");
    SendMessageW(app.window,WM_COMMAND,MAKEWPARAM(TabPaint,BN_CLICKED),reinterpret_cast<LPARAM>(app.control(TabPaint)));
    checkUi(!app.session->canPaint()&&!IsWindowEnabled(app.control(BrushSize)),"empty catalog must disable painting");
    app.exportPrefsPath=fixture/"preferences";
    app.replaceArtRoot(fixture/L"artes ç"/"assets");app.render();
    checkUi(app.session->engine().selected(Category::Body)&&IsWindowEnabled(app.control(Export)),
            "valid assets root did not enable export");
    checkUi(discoverArtRoot(fixture)==fixture/L"artes ç","packaged nested art root not discovered");
    auto root=app.root;auto before=app.session->engine().state().palette;
    SendMessageW(app.window,WM_COMMAND,MAKEWPARAM(TabParts,BN_CLICKED),0);
    app.choose(CategoryBox,0);SendMessageW(app.panelHost,WM_COMMAND,MAKEWPARAM(CategoryBox,CBN_SELCHANGE),reinterpret_cast<LPARAM>(app.control(CategoryBox)));
    checkUi(app.testError.empty()&&app.selected(AssetBox)==0,"body selection not synchronized");
    app.choose(AssetBox,1);SendMessageW(app.panelHost,WM_COMMAND,MAKEWPARAM(AssetBox,CBN_SELCHANGE),reinterpret_cast<LPARAM>(app.control(AssetBox)));
    checkUi(!app.testError.empty()&&app.session->engine().selected(Category::Body)==1&&app.selected(AssetBox)==0,
            "invalid PNG changed selected body or left controls inconsistent");
    app.testError.clear();
    checkUi(App::readPath(app.exportPrefsPath/L"native-art-root.txt")==root,"art root preference not saved");
    {
        App restarted(app.instance,fixture/"empty",false,128,true,app.exportPrefsPath);
        checkUi(restarted.root==root&&restarted.session->engine().selected(Category::Body),"art root not restored on restart");
        App explicitRoot(app.instance,fixture/"empty",false,128,false,app.exportPrefsPath);
        checkUi(explicitRoot.root==fixture/"empty"&&!explicitRoot.session->engine().selected(Category::Body),"explicit root ignored");
    }
    bool rejected=false;try{app.replaceArtRoot(fixture/"empty");}catch(const std::runtime_error&){rejected=true;}
    checkUi(rejected&&app.root==root&&app.session->engine().state().palette==before&&app.session->engine().selected(Category::Body),
            "invalid asset folder discarded open document");
    App::writePath(app.exportPrefsPath/L"native-art-root.txt",fixture/"empty");
    {
        App fallback(app.instance,root,false,128,true,app.exportPrefsPath);
        checkUi(fallback.root==root&&fallback.session->engine().selected(Category::Body),"stale art root broke startup");
    }
    auto pref=fixture/"path.txt";
    {std::ofstream f(pref);f<<"not a directory";}
    checkUi(checkedExportDirectory(fixture)==std::filesystem::canonical(fixture),"valid export directory rejected");
    bool fileRejected=false;try{checkedExportDirectory(pref);}catch(const std::runtime_error&){fileRejected=true;}
    checkUi(fileRejected,"export folder command accepted a regular file");
    bool absentRejected=false;try{checkedExportDirectory(fixture/"missing");}catch(const std::runtime_error&){absentRejected=true;}
    checkUi(absentRejected,"export folder command accepted a missing path");
    {std::ofstream f(pref,std::ios::binary);f<<"C:\\Arte\r\n";}
    checkUi(App::readPath(pref)==std::filesystem::path(L"C:\\Arte"),"normal CRLF preference rejected");
    {std::ofstream f(pref,std::ios::binary);f.put(static_cast<char>(0xff));}
    checkUi(App::readPath(pref).empty(),"invalid UTF-8 preference was accepted");
    {std::ofstream f(pref,std::ios::binary);f<<std::string(33000,'x');}
    checkUi(App::readPath(pref).empty(),"oversized preference was accepted");
}

}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int code=1;bool smoke=false,smokeFull=false,smokeEmptyMode=false,smokeLegacy=false;std::filesystem::path fixture;
    try{
        INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_BAR_CLASSES};InitCommonControlsEx(&cc);
        SetProcessDPIAware();
        int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        smokeFull=argc>1&&std::wstring_view(argv[1])==L"--ui-smoke-full";
        smokeEmptyMode=argc>1&&std::wstring_view(argv[1])==L"--ui-smoke-empty";
        smokeLegacy=argc>1&&std::wstring_view(argv[1])==L"--ui-smoke-legacy";
        smoke=smokeFull||smokeEmptyMode||smokeLegacy||(argc>1&&std::wstring_view(argv[1])==L"--ui-smoke-test");
        std::filesystem::path root=argc>1?normalizedArtRoot(std::filesystem::path(argv[1])):defaultArtRoot();
        if(argv)LocalFree(argv);
        if(smoke){
            fixture=std::filesystem::temp_directory_path()/(L"AvatarNativeSmoke-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
            root=smokeEmptyMode?fixture/"empty":fixture;
            std::filesystem::create_directories(root);
            auto art=smokeEmptyMode?fixture/L"artes ç":root;
            int size=smokeFull?2000:128;
            for(auto mode:{Mode::Portrait,Mode::WholeBody})for(auto cat:{Category::Body,Category::Outfit}){
                auto dir=art/"assets"/modeDirectory(mode)/categoryDirectory(cat);
                std::filesystem::create_directories(dir);
                Image image(size,size);
                int edge=size/16;
                for(int y=edge;y<size-edge;++y)for(int x=edge;x<size-edge;++x)image.at(x,y)=cat==Category::Body?Pixel{255,255,255,255}:Pixel{255,0,255,255};
                savePng(dir/"001.png",image);
                if(smokeEmptyMode&&mode==Mode::Portrait&&cat==Category::Body)
                    std::ofstream(dir/"002.png")<<"damaged PNG";
            }
            if(smokeLegacy)for(auto mode:{Mode::Portrait,Mode::WholeBody})for(int n=2;n<=14;++n){
                auto cat=static_cast<Category>(n);if(cat==Category::Outfit)continue;
                auto dir=root/"assets"/modeDirectory(mode)/categoryDirectory(cat);std::filesystem::create_directories(dir);
                Image image(size,size);image.at(12,12)={255,255,255,255};
                for(int j=1;j<=(cat==Category::Eyes?5:1);++j)savePng(dir/("00"+std::to_string(j)+".png"),image);
            }
        }
        App app(instance,root,!smoke,smoke&&!smokeFull?128:2000,argc<=1);
        WNDCLASSW main{};main.lpfnWndProc=MainProc;main.hInstance=instance;main.lpszClassName=windowClass;
        main.hCursor=LoadCursorW(nullptr,IDC_ARROW);main.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        WNDCLASSW canvas{};canvas.lpfnWndProc=CanvasProc;canvas.hInstance=instance;canvas.lpszClassName=canvasClass;
        canvas.hCursor=LoadCursorW(nullptr,IDC_CROSS);canvas.style=CS_HREDRAW|CS_VREDRAW;
        WNDCLASSW sidebar{};sidebar.lpfnWndProc=PanelProc;sidebar.hInstance=instance;sidebar.lpszClassName=panelClass;sidebar.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&main)||!RegisterClassW(&canvas)||!RegisterClassW(&sidebar))throw std::runtime_error("cannot register native windows");
        RECT work{};int initialW=1200,initialH=800;
        if(SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)){
            initialW=std::min(initialW,std::max(660,static_cast<int>(work.right-work.left)));
            initialH=std::min(initialH,std::max(440,static_cast<int>(work.bottom-work.top)));
        }
        HWND hwnd=CreateWindowExW(0,windowClass,L"Avatar Studio Native",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
                                  CW_USEDEFAULT,CW_USEDEFAULT,initialW,initialH,nullptr,nullptr,instance,&app);
        if(!hwnd)throw std::runtime_error("cannot create editor window");
        if(smoke){
            try{if(smokeEmptyMode)smokeEmpty(app,fixture);else if(smokeLegacy)smokeLegacyControls(app);else smokeControls(app);code=0;}catch(const std::exception& e){std::fprintf(stderr,"Win32 smoke: %s\n",e.what());code=1;}
            DestroyWindow(hwnd);
            std::error_code ec;std::filesystem::remove_all(fixture,ec);
            if(SUCCEEDED(com))CoUninitialize();return code;
        }
        ShowWindow(hwnd,show);UpdateWindow(hwnd);
        ACCEL bindings[]={{FVIRTKEY|FCONTROL,'Z',Undo},{FVIRTKEY|FCONTROL,'Y',Redo},
            {FVIRTKEY|FCONTROL|FSHIFT,'Z',Redo},{FVIRTKEY|FCONTROL,'S',Save},
            {FVIRTKEY|FCONTROL,'O',Open},{FVIRTKEY|FCONTROL,'0',ResetView},{FVIRTKEY|FCONTROL,'E',QuickEraser},{FVIRTKEY|FCONTROL,'D',ClearSelectionBtn},{FVIRTKEY|FCONTROL,'C',CopyPaint},{FVIRTKEY|FCONTROL,'V',PastePaint},{FVIRTKEY|FCONTROL,'X',CutPaint},{FVIRTKEY,VK_DELETE,DeletePaint},{FVIRTKEY,VK_ESCAPE,CancelTransform}};
        HACCEL shortcuts=CreateAcceleratorTableW(bindings,static_cast<int>(std::size(bindings)));
        MSG msg{};BOOL result;
        while((result=GetMessageW(&msg,nullptr,0,0))>0){
            HWND focus=GetFocus();
            bool editFocus=focus==app.control(MaterialName)||focus==app.control(MaterialLength)||focus==app.control(MaterialAngle)||focus==app.control(PaletteHex)||focus==app.control(BrushHex)||focus==app.control(LayerTintHex);
            bool textKey=editFocus&&msg.message==WM_KEYDOWN&&(msg.wParam==VK_DELETE||
                ((GetKeyState(VK_CONTROL)&0x8000)&&(msg.wParam=='A'||msg.wParam=='Z'||msg.wParam=='Y'||msg.wParam=='C'||msg.wParam=='V'||msg.wParam=='X')));
            if(textKey||!shortcuts||!TranslateAcceleratorW(hwnd,shortcuts,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        if(shortcuts)DestroyAcceleratorTable(shortcuts);
        code=result<0?1:static_cast<int>(msg.wParam);
    }catch(const std::exception& e){
        if(smoke){std::fprintf(stderr,"Win32 smoke: %s\n",e.what());std::error_code ec;std::filesystem::remove_all(fixture,ec);}
        else MessageBoxW(nullptr,wide(e.what()).c_str(),L"Avatar Studio",MB_OK|MB_ICONERROR);
    }
    if(SUCCEEDED(com))CoUninitialize();return code;
}
