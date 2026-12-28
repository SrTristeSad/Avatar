#include "avatar/editor.hpp"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace avatar;
constexpr int panelWidth=332,toolbarHeight=52,statusHeight=30;
constexpr COLORREF background=RGB(29,32,36),panel=RGB(40,44,49),foreground=RGB(230,233,237);
constexpr wchar_t windowClass[]=L"AvatarStudioNativeMain",canvasClass[]=L"AvatarStudioNativeCanvas";
enum Id:int {Root=100,Open,Save,Export,ModeBox,Background,TabParts,TabEffects,TabPaint,
    CategoryBox,AssetBox,Color1,Color2,Color3,Random,RandomColor,Raw,EffectsEnabled,
    Strength,Cel,Gloss,Cast,Angle,Volume,Blush,TextureStyle,TextureAmount,IrisStyle,
    PaintTarget,ChannelBox,PresetBox,BrushColor,BrushSize,BrushFlow,LayerOpacity,Undo,Redo,Stamp,Quality};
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
std::filesystem::path chooseRoot(HWND owner){
    BROWSEINFOW bi{};bi.hwndOwner=owner;bi.lpszTitle=L"Selecione a pasta do Avatar (contendo assets)";
    bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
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
struct Widget{HWND hwnd{};int id{},group{},x{},y{},w{},h{};};
struct App{
    HINSTANCE instance{};HWND window{},canvas{},status{};HFONT font{};
    HBRUSH bgBrush{},panelBrush{};std::unique_ptr<EditorSession> session;
    std::vector<Widget> widgets;std::vector<std::uint32_t> pixels;
    int frameSize{},tab{},previewSize{500},activePreset{};bool pending{},closing{};
    std::filesystem::path root,project;
    explicit App(HINSTANCE h,std::filesystem::path initial):instance(h),root(std::move(initial)){
        session=std::make_unique<EditorSession>(root);
        bgBrush=CreateSolidBrush(background);panelBrush=CreateSolidBrush(panel);
        font=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    }
    ~App(){DeleteObject(bgBrush);DeleteObject(panelBrush);}
    HWND control(int id)const{for(auto w:widgets)if(w.id==id)return w.hwnd;return nullptr;}
    HWND add(int id,int group,int x,int y,int w,int h,const wchar_t* cls,const wchar_t* text,DWORD style){
        HWND child=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,w,h,window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);
        if(!child)throw std::runtime_error("cannot create native control");
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        widgets.push_back({child,id,group,x,y,w,h});return child;
    }
    void button(int id,int group,int x,int y,int w,const wchar_t* name,DWORD style=BS_PUSHBUTTON){add(id,group,x,y,w,29,L"BUTTON",name,style|WS_TABSTOP);}
    void label(int group,int x,int y,int w,const wchar_t* text){add(0,group,x,y,w,19,L"STATIC",text,SS_LEFT);}
    void combo(int id,int group,int x,int y,int w){add(id,group,x,y,w,300,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);}
    void item(int id,const wchar_t* text){SendMessageW(control(id),CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));}
    void choose(int id,int n){SendMessageW(control(id),CB_SETCURSEL,n,0);}
    int selected(int id)const{return static_cast<int>(SendMessageW(control(id),CB_GETCURSEL,0,0));}
    void check(int id,bool v){SendMessageW(control(id),BM_SETCHECK,v?BST_CHECKED:BST_UNCHECKED,0);}
    bool checked(int id)const{return SendMessageW(control(id),BM_GETCHECK,0,0)==BST_CHECKED;}
    void setText(int id,const std::wstring& text){SetWindowTextW(control(id),text.c_str());}
    void slider(int id,int group,int y,const wchar_t* name,int max){
        label(group,12,y,300,name);
        auto h=add(id,group,12,y+18,303,27,TRACKBAR_CLASSW,L"",TBS_NOTICKS|WS_TABSTOP);
        SendMessageW(h,TBM_SETRANGE,TRUE,MAKELPARAM(0,max));
    }
    void slide(int id,int value){SendMessageW(control(id),TBM_SETPOS,TRUE,value);}
    int slideValue(int id)const{return static_cast<int>(SendMessageW(control(id),TBM_GETPOS,0,0));}
    void build(){
        canvas=CreateWindowExW(0,canvasClass,L"",WS_CHILD|WS_VISIBLE,0,0,1,1,window,nullptr,instance,this);
        status=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_LEFT,0,0,1,1,window,nullptr,instance,nullptr);
        SendMessageW(status,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);
        button(Root,-1,12,11,100,L"Artes…");button(Open,-1,118,11,90,L"Abrir…");
        button(Save,-1,214,11,90,L"Salvar…");button(Export,-1,310,11,98,L"Exportar…");
        combo(ModeBox,-1,420,12,140);item(ModeBox,L"Retrato");item(ModeBox,L"Corpo inteiro");
        button(Background,-1,574,11,102,L"Fundo",BS_AUTOCHECKBOX);
        combo(Quality,-1,686,12,125);for(auto t:{L"Prévia 500",L"Prévia 1000",L"Resolução real"})item(Quality,t);choose(Quality,0);
        button(TabParts,-2,12,5,96,L"Peças");button(TabEffects,-2,114,5,96,L"Efeitos");button(TabPaint,-2,216,5,104,L"Pintura");
        label(0,12,48,300,L"Categoria");combo(CategoryBox,0,12,69,308);for(auto t:categoryNames)item(CategoryBox,t);
        label(0,12,106,300,L"Peça do catálogo");combo(AssetBox,0,12,127,308);
        label(0,12,165,300,L"Cores do material");
        button(Color1,0,12,187,308,L"Cor principal");button(Color2,0,12,222,308,L"Cor secundária");button(Color3,0,12,257,308,L"Terceira cor");
        button(Random,0,12,305,150,L"Sortear avatar");button(RandomColor,0,170,305,150,L"Sortear cores");
        button(Raw,0,12,350,308,L"Arte original",BS_AUTOCHECKBOX);
        button(EffectsEnabled,0,12,384,308,L"Aplicar efeitos e pintura",BS_AUTOCHECKBOX);
        slider(Strength,1,48,L"Sombra",100);slider(Cel,1,93,L"Sombra marcada",100);
        slider(Gloss,1,138,L"Luz de recorte",100);slider(Cast,1,183,L"Sombra projetada",100);
        slider(Angle,1,228,L"Ângulo da luz",360);slider(Volume,1,273,L"Largura / volume",100);
        slider(Blush,1,318,L"Rubor",100);
        label(1,12,366,300,L"Textura da peça");combo(TextureStyle,1,12,386,308);
        for(auto t:{L"Nenhuma",L"Trama 1",L"Trama 2",L"Trama 3",L"Trama 4",L"Trama 5",L"Trama 6"})item(TextureStyle,t);
        slider(TextureAmount,1,421,L"Intensidade da textura",100);
        label(1,12,472,300,L"Modelo de íris");combo(IrisStyle,1,12,493,308);
        for(int i=0;i<=38;++i){auto name=L"Íris "+std::to_wstring(i);item(IrisStyle,name.c_str());}
        add(PaintTarget,2,12,48,308,19,L"STATIC",L"Camada",SS_LEFT);combo(ChannelBox,2,12,69,308);
        for(auto t:{L"Desenho",L"Textura",L"Sombra",L"Luz"})item(ChannelBox,t);
        label(2,12,105,300,L"Pincel");combo(PresetBox,2,12,126,308);
        for(auto preset:brushPresets())item(PresetBox,wide(preset.label).c_str());item(PresetBox,L"Estampa PNG");
        button(BrushColor,2,12,163,308,L"Cor do pincel");
        slider(BrushSize,2,203,L"Tamanho (px)",500);slider(BrushFlow,2,250,L"Fluxo",100);
        slider(LayerOpacity,2,297,L"Opacidade da camada",100);
        button(Undo,2,12,349,150,L"Desfazer");button(Redo,2,170,349,150,L"Refazer");
        button(Stamp,2,12,390,308,L"Importar estampa PNG…");
        label(2,12,435,308,L"Arraste sobre a prévia para desenhar.");
        sync();layout();requestFrame();
    }
    void layout(){
        RECT r{};GetClientRect(window,&r);int w=r.right,h=r.bottom;
        int panelX=std::max(0,w-panelWidth);
        MoveWindow(canvas,0,toolbarHeight,panelX,std::max(1,h-toolbarHeight-statusHeight),TRUE);
        MoveWindow(status,12,h-statusHeight+6,std::max(1,w-24),22,TRUE);
        for(auto a:widgets){
            int x=a.group==-1?a.x:panelX+a.x;
            int y=a.group==-1?a.y:toolbarHeight+a.y;
            MoveWindow(a.hwnd,x,y,a.w,a.h,TRUE);
            ShowWindow(a.hwnd,a.group<0||a.group==tab?SW_SHOW:SW_HIDE);
        }
        InvalidateRect(window,nullptr,TRUE);InvalidateRect(canvas,nullptr,FALSE);
    }
    Rect viewport()const{
        RECT r{};GetClientRect(canvas,&r);
        int w=static_cast<int>(r.right),h=static_cast<int>(r.bottom);
        int side=std::max(1,std::min(w,h)-36),x=(w-side)/2,y=(h-side)/2;
        return {x,y,x+side,y+side};
    }
    void refreshAssets(){
        auto& e=session->engine();auto c=session->category();
        SendMessageW(control(AssetBox),CB_RESETCONTENT,0,0);
        const auto& list=e.catalog().list(e.mode(),c);
        bool allowNone=c!=Category::Body||list.empty();
        if(allowNone)item(AssetBox,L"Sem peça");
        for(const auto& a:list)item(AssetBox,a.filename.c_str());
        choose(AssetBox,allowNone?e.selected(c):e.selected(c)-1);
        EnableWindow(control(AssetBox),!list.empty());
        for(unsigned i=0;i<3;++i){
            bool enabled=i<session->colorCount();EnableWindow(control(Color1+i),enabled);
            setText(Color1+i,enabled?(std::wstring(L"Cor ")+std::to_wstring(i+1)+L"   "+hex(session->color(i))):L"—");
        }
    }
    void sync(){
        auto& e=session->engine();
        choose(ModeBox,e.mode()==Mode::Portrait?0:1);choose(CategoryBox,static_cast<int>(session->category())-1);
        check(Background,e.state().backgroundOn);check(Raw,e.state().rawPreview);check(EffectsEnabled,e.state().effectsEnabled);
        refreshAssets();
        const auto& f=e.state().effects;
        slide(Strength,int(f.strength*100));slide(Cel,int(f.cel*100));slide(Gloss,int(f.gloss*100));slide(Cast,int(f.castStrength*100));
        slide(Angle,int(std::fmod(f.angle+360.f,360.f)));slide(Volume,int(f.volume*100));slide(Blush,int(f.blush*100));
        bool has=e.selected(session->category())>0;EnableWindow(control(TextureStyle),has);EnableWindow(control(TextureAmount),has);
        if(has){auto& finish=e.finish(session->category());choose(TextureStyle,finish.textureStyle);slide(TextureAmount,int(finish.textureAmount*100));}
        choose(IrisStyle,e.state().eyes.style);choose(ChannelBox,static_cast<int>(session->channel()));
        setText(BrushColor,L"Cor do pincel   "+hex(session->brush().color));slide(BrushSize,int(session->brush().size));slide(BrushFlow,int(session->brush().flow*100));
        choose(PresetBox,activePreset);
        SendMessageW(control(BrushSize),TBM_SETRANGEMAX,TRUE,
            session->brush().image.get()?2000:500);
        slide(BrushSize,int(session->brush().size));
        setText(PaintTarget,std::wstring(L"Camada: ")+categoryNames[static_cast<int>(session->category())-1]);
        bool paint=session->canPaint();
        for(int id:{ChannelBox,PresetBox,BrushColor,BrushSize,BrushFlow,LayerOpacity,Undo,Redo,Stamp})EnableWindow(control(id),paint);
        // Query opacity without loading a fresh editable layer just for the panel.
        slide(LayerOpacity,int(session->layerOpacity()*100));
    }
    void requestFrame(){if(!pending&&!closing){pending=true;SetTimer(window,1,20,nullptr);}}
    void render(){
        pending=false;KillTimer(window,1);
        auto& e=session->engine();int size=std::min(e.canvasSize(),previewSize);
        auto image=e.renderPreview(size);frameSize=image.width();pixels.resize(image.pixels().size());
        for(int y=0;y<frameSize;++y)for(int x=0;x<frameSize;++x){
            auto p=image.at(x,y);unsigned checker=((x/std::max(1,frameSize/24)+y/std::max(1,frameSize/24))%2)?72:57;
            auto blend=[&](unsigned c){return (c*p.a+checker*(255-p.a)+127)/255;};
            pixels[static_cast<std::size_t>(y)*frameSize+x]=blend(p.b)|(blend(p.g)<<8)|(blend(p.r)<<16);
        }
        auto mem=e.memoryStats();std::wstring message=L"Prévia "+std::to_wstring(frameSize)+L" px    |    "+std::to_wstring(mem.estimatedBytes()/1048576)+L" MiB em buffers";
        if(!e.selected(Category::Body))message+=L"    |    Selecione uma pasta com assets";
        if(session->dirty())message+=L"    |    Alterações não salvas";
        SetWindowTextW(status,message.c_str());InvalidateRect(canvas,nullptr,FALSE);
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
        EndPaint(canvas,&ps);
    }
    bool discard(){return !session->dirty()||MessageBoxW(window,L"Descartar alterações não salvas?",L"Avatar Studio",MB_YESNO|MB_ICONWARNING)==IDYES;}
    void saveProject(){
        auto path=project.empty()?dialogFile(window,true,L"Projeto Avatar (*.avatar)\0*.avatar\0\0",L"avatar"):project;
        if(!path.empty()){session->save(path);project=path;requestFrame();}
    }
    void handleCommand(int id,int notification){
        if(session->strokeActive()){session->cancelStroke();if(GetCapture()==canvas)ReleaseCapture();}
        auto& e=session->engine();
        if(notification==CBN_SELCHANGE){
            int n=selected(id);if(n<0)return;
            switch(id){
                case ModeBox:session->setMode(n?Mode::WholeBody:Mode::Portrait);sync();break;
                case CategoryBox:session->setCategory(static_cast<Category>(n+1));sync();break;
                case AssetBox:session->select(n+(session->category()==Category::Body?1:0));sync();break;
                case Quality:previewSize=n==0?500:n==1?1000:e.canvasSize();break;
                case ChannelBox:session->setChannel(static_cast<Channel>(n));sync();break;
                case PresetBox:
                    if(static_cast<std::size_t>(n)<brushPresets().size()){
                        session->usePreset(brushPresets()[n].id);activePreset=n;
                    }else if(!session->brush().image.get()){
                        auto path=dialogFile(window,false,L"Imagem PNG (*.png)\0*.png\0\0",L"png");
                        if(!path.empty()){session->stampImage(path);activePreset=n;}
                    }
                    sync();break;
                case TextureStyle:if(e.selected(session->category())){e.finish(session->category()).textureStyle=n;session->markDirty();}break;
                case IrisStyle:e.eyes().style=n;session->markDirty();break;
                default:return;
            }
            requestFrame();return;
        }
        if(notification!=BN_CLICKED)return;
        switch(id){
            case Root:{
                if(!discard())return;auto dir=chooseRoot(window);if(dir.empty())return;
                auto replacement=std::make_unique<EditorSession>(dir);session=std::move(replacement);root=dir;project.clear();activePreset=0;sync();break;
            }
            case Open:{
                if(!discard())return;auto path=dialogFile(window,false,L"Projetos Avatar (*.avatar;*.txt)\0*.avatar;*.txt\0\0",L"avatar");
                if(path.empty())return;auto report=session->open(path);project=report.legacy?std::filesystem::path{}:path;
                if(!report.warnings.empty())MessageBoxW(window,wide(report.warnings.front()).c_str(),L"Importação",MB_OK|MB_ICONINFORMATION);
                sync();break;
            }
            case Save:saveProject();return;
            case Export:{auto path=dialogFile(window,true,L"Imagem PNG (*.png)\0*.png\0\0",L"png");if(!path.empty()){session->endStroke();e.exportPng(path);}break;}
            case TabParts:case TabEffects:case TabPaint:session->cancelStroke();tab=id-TabParts;layout();sync();break;
            case Background:e.setBackground(checked(id));session->markDirty();break;
            case Raw:e.setRawPreview(checked(id));session->markDirty();break;
            case EffectsEnabled:e.setEffectsEnabled(checked(id));session->markDirty();break;
            case Random:e.randomize();session->markDirty();sync();break;
            case RandomColor:e.randomColors();session->markDirty();sync();break;
            case Color1:case Color2:case Color3:{auto slot=static_cast<unsigned>(id-Color1);auto p=session->color(slot);if(colorDialog(window,p))session->setColor(slot,p);sync();break;}
            case BrushColor:{auto p=session->brush().color;if(colorDialog(window,p))session->brush().color=p;sync();break;}
            case Undo:session->undo();break;
            case Redo:session->redo();break;
            case Stamp:{auto path=dialogFile(window,false,L"Imagem PNG (*.png)\0*.png\0\0",L"png");if(!path.empty()){session->stampImage(path);activePreset=static_cast<int>(brushPresets().size());sync();}break;}
            default:return;
        }
        requestFrame();
    }
    void handleSlider(HWND sliderWindow){
        int id=GetDlgCtrlID(sliderWindow);int n=slideValue(id);float value=n/100.f;
        auto& e=session->engine();auto& f=e.effects();
        switch(id){
            case Strength:f.strength=value;break;case Cel:f.cel=value;break;case Gloss:f.gloss=value;break;
            case Cast:f.castStrength=value;break;case Angle:f.angle=static_cast<float>(n);break;
            case Volume:f.volume=value;break;case Blush:f.blush=value;break;
            case TextureAmount:if(e.selected(session->category()))e.finish(session->category()).textureAmount=value;break;
            case BrushSize:session->brush().size=static_cast<float>(std::max(1,n));return;
            case BrushFlow:session->brush().flow=value;return;
            case LayerOpacity:if(session->canPaint())session->setLayerOpacity(value);break;
            default:return;
        }
        session->markDirty();requestFrame();
    }
    void error(const std::exception& e){MessageBoxW(window,wide(e.what()).c_str(),L"Avatar Studio",MB_OK|MB_ICONERROR);}
};

LRESULT CALLBACK CanvasProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    try{
        switch(msg){
            case WM_PAINT:app->paintCanvas();return 0;
            case WM_ERASEBKGND:return 1;
            case WM_LBUTTONDOWN:
                if(app->tab==2&&app->session->beginStroke(app->viewport(),GET_X_LPARAM(lp),GET_Y_LPARAM(lp))){
                    SetCapture(hwnd);app->requestFrame();
                }return 0;
            case WM_MOUSEMOVE:
                if(app->session->strokeActive()){app->session->appendStroke(app->viewport(),GET_X_LPARAM(lp),GET_Y_LPARAM(lp));app->requestFrame();}return 0;
            case WM_LBUTTONUP:
                if(app->session->strokeActive()){app->session->appendStroke(app->viewport(),GET_X_LPARAM(lp),GET_Y_LPARAM(lp));app->session->endStroke();ReleaseCapture();app->requestFrame();}return 0;
            case WM_CAPTURECHANGED:app->session->cancelStroke();app->requestFrame();return 0;
            default:break;
        }
    }catch(const std::exception& e){app->session->cancelStroke();if(GetCapture()==hwnd)ReleaseCapture();app->error(e);app->requestFrame();}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
LRESULT CALLBACK MainProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){auto c=reinterpret_cast<CREATESTRUCTW*>(lp);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c->lpCreateParams));}
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    try{
        switch(msg){
            case WM_CREATE:app->window=hwnd;app->build();return 0;
            case WM_SIZE:if(app->canvas)app->layout();return 0;
            case WM_GETMINMAXINFO:{auto* mm=reinterpret_cast<MINMAXINFO*>(lp);mm->ptMinTrackSize={940,690};return 0;}
            case WM_COMMAND:app->handleCommand(LOWORD(wp),HIWORD(wp));return 0;
            case WM_HSCROLL:if(lp)app->handleSlider(reinterpret_cast<HWND>(lp));return 0;
            case WM_TIMER:if(wp==1){app->render();return 0;}break;
            case WM_CTLCOLORSTATIC:{auto dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,foreground);SetBkColor(dc,panel);return reinterpret_cast<LRESULT>(app->panelBrush);}
            case WM_ERASEBKGND:{
                auto dc=reinterpret_cast<HDC>(wp);RECT r{};GetClientRect(hwnd,&r);FillRect(dc,&r,app->panelBrush);return 1;
            }
            case WM_CLOSE:app->session->endStroke();if(app->discard()){app->closing=true;DestroyWindow(hwnd);}return 0;
            case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
            default:break;
        }
    }catch(const std::exception& e){app->error(e);if(msg==WM_CREATE)return -1;}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int code=1;
    try{
        INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_BAR_CLASSES};InitCommonControlsEx(&cc);
        SetProcessDPIAware();
        int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        std::filesystem::path root=argc>1?std::filesystem::path(argv[1]):std::filesystem::current_path();
        if(argv)LocalFree(argv);
        App app(instance,root);
        WNDCLASSW main{};main.lpfnWndProc=MainProc;main.hInstance=instance;main.lpszClassName=windowClass;
        main.hCursor=LoadCursorW(nullptr,IDC_ARROW);main.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        WNDCLASSW canvas{};canvas.lpfnWndProc=CanvasProc;canvas.hInstance=instance;canvas.lpszClassName=canvasClass;
        canvas.hCursor=LoadCursorW(nullptr,IDC_CROSS);canvas.style=CS_HREDRAW|CS_VREDRAW;
        if(!RegisterClassW(&main)||!RegisterClassW(&canvas))throw std::runtime_error("cannot register native windows");
        HWND hwnd=CreateWindowExW(0,windowClass,L"Avatar Studio Native",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
                                  CW_USEDEFAULT,CW_USEDEFAULT,1200,800,nullptr,nullptr,instance,&app);
        if(!hwnd)throw std::runtime_error("cannot create editor window");
        ShowWindow(hwnd,show);UpdateWindow(hwnd);
        MSG msg{};BOOL result;
        while((result=GetMessageW(&msg,nullptr,0,0))>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        code=result<0?1:static_cast<int>(msg.wParam);
    }catch(const std::exception& e){MessageBoxW(nullptr,wide(e.what()).c_str(),L"Avatar Studio",MB_OK|MB_ICONERROR);}
    if(SUCCEEDED(com))CoUninitialize();return code;
}
