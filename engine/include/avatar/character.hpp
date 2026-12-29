#pragma once

#include "avatar/paint.hpp"
#include <array>
#include <filesystem>
#include <map>
#include <string_view>
#include <random>

namespace avatar {
enum class Mode { Portrait, WholeBody };
enum class Category : int {
    Body=1, BackHair, FrontHair, CompleteHair, Eyes, Brows, Mouth, Nose,
    Outfit, Upper, Lower, Accessory, Socks, Shoes
};
constexpr std::size_t categoryCount=14;
std::string_view modeDirectory(Mode mode);
std::string_view categoryDirectory(Category category);

struct Asset {
    std::filesystem::path path;
    std::filesystem::path filename;
};
class Catalog {
public:
    explicit Catalog(const std::filesystem::path& projectRoot);
    const std::vector<Asset>& list(Mode mode,Category category) const;
    // Legacy Lua selections are one-based positions in the sorted PNG listing.
    const Asset& at(Mode mode,Category category,int ordinal) const;
private:
    using Lists=std::array<std::vector<Asset>,categoryCount>;
    std::array<Lists,2> lists_;
};

struct ThreeColors {
    Pixel primary{187,162,216,255}, secondary{245,198,211,255}, third{237,225,201,255};
    bool operator==(const ThreeColors&) const = default;
};
struct Palette {
    Pixel skin{242,198,168,255},hair{155,98,72,255},iris{96,154,176,255},
          brow{121,81,62,255},accessory{234,161,189,255},hairExtra{255,202,235,255},
          hairExtra2{202,248,255,255},clothWhite{255,255,255,255},
          shoeDetail{231,163,204,255},background{255,255,255,255};
    Pixel irisRight{182,129,212,255},lineColor{53,35,51,255},shadowColor{176,160,198,255},blushColor{217,95,120,255};
    ThreeColors outfit,upper,lower,shoe{{194,177,215,255},{245,198,211,255},{237,225,201,255}};
    bool linkBrows{true};
    bool operator==(const Palette&) const = default;
};
struct EyeSettings {
    int style{2},rightStyle{2}; // IDs 0–38, including legacy ID 7.
    float pupil{.48f},shine{.85f};
    bool heterochromia{false};
    bool operator==(const EyeSettings&) const = default;
};
struct Effects {
    float strength{0},cel{0},gloss{0},warmth{0},castStrength{0};
    float volume{.65f},angle{315},elevation{38};
    float blush{0},spread{.065f};
    int lineMode{0}; // 0 original, 1 custom, 2 material-tinted
    float lineTolerance{.10f};
    bool lineEyes{false},lineMouth{false};
    int freckles{0},seed{42};
    float freckleOpacity{.55f},freckleSize{1};
    bool operator==(const Effects&) const = default;
};
struct Finish {
    int textureStyle{0};
    float textureAmount{.45f},textureScale{1.5f};
    float shadow{1},rim{1},line{1};
    bool operator==(const Finish&) const = default;
};
struct VisualContext {
    EyeSettings eyes;
    Effects effects;
    Finish finish;
    bool effectsEnabled{true};
    // Immutable source silhouettes, not rendered colors.
    const Image* hairCaster{nullptr};
    const Image* garmentCaster{nullptr};
    const Image* upperCaster{nullptr};
};
struct CharacterState {
    std::array<int,categoryCount> selected{};
    Palette palette;
    EyeSettings eyes;
    Effects effects;
    bool backgroundOn{false},browsInFront{true},rawPreview{false},effectsEnabled{true};
    bool operator==(const CharacterState&) const = default;
};
struct MaterialImage {
    Image image;
    std::vector<std::uint8_t> editableMask;
};
// CPU port of the original shader's palette/material classification.
// Without visual context this performs palette classification only.
MaterialImage recolor(const Image& image,Mode mode,Category category,int ordinal,const Palette& palette,
                      const VisualContext* visual=nullptr,unsigned workers=0);
Image recolorRegion(const Image& source,Rect region,Mode mode,Category category,int ordinal,
                    const Palette& palette,const VisualContext* visual=nullptr,unsigned workers=0);
// Shade only preview samples; region is in preview canvas coordinates.
Image recolorPreviewRegion(const Image& source,Rect region,int width,int height,Mode mode,
                           Category category,int ordinal,const Palette& palette,
                           const VisualContext* visual=nullptr,unsigned workers=0);
Image irisPreview(Pixel base,int style,float pupil=.48f,float shine=.85f,int size=128);
void applyFreckles(Image& image,Mode mode,const Palette& palette,const Effects& settings,int nativeWidth=0,int nativeHeight=0);

struct ProjectLoadReport {
    bool legacy{false};
    std::vector<std::string> warnings;
};
enum class LightPreset { Flat, Soft, Cartoon, Dramatic };
std::span<const Pixel> skinTones() noexcept;
struct AvatarExport {std::filesystem::path png,project;};
struct PaletteDraw {std::string theme;int skinGroup{};};
struct RenderStats {
    std::uint64_t frames{},frameHits{},materialHits{},materialMisses{},paintHits{},paintMisses{},evictions{};
    std::size_t cachedPieceBytes{},cachedFrameBytes{};
};
struct MemoryStats {
    std::size_t sourceBytes{},maskBytes{},paintBytes{},historyCacheBytes{},pieceCacheBytes{},frameCacheBytes{},targetBytes{};
    std::size_t estimatedBytes()const noexcept{
        return sourceBytes+maskBytes+paintBytes+historyCacheBytes+pieceCacheBytes+frameCacheBytes;
    }
    bool overTarget()const noexcept{return targetBytes&&estimatedBytes()>targetBytes;}
};
class CharacterEngine {
public:
    explicit CharacterEngine(const std::filesystem::path& projectRoot,int canvasSize=2000);
    const Catalog& catalog() const noexcept {return catalog_;}
    Mode mode() const noexcept {return mode_;}
    void switchMode(Mode mode);
    const CharacterState& state() const;
    Palette& palette();
    EyeSettings& eyes();
    Effects& effects();
    Finish& finish(Category category);
    void setBackground(bool enabled);
    void setBrowsInFront(bool enabled);
    void setRawPreview(bool enabled);
    void setEffectsEnabled(bool enabled);
    void select(Category category,int ordinal);
    int selected(Category category) const;
    // Returns editable data for the current piece. Its paint is retained when
    // switching pieces/modes; references remain valid for edited pieces.
    Piece& edit(Category category);
    const Piece* editedPiece(Category category)const;
    int canvasSize()const noexcept{return size_;}
    Image render();
    Image renderPreview(int size);
    Image renderSurfacePreview(int size,Category category,Channel channel,const SurfaceDraft& draft);
    // Soft target for reclaimable caches; edited originals are never discarded.
    void setMemoryTarget(std::size_t bytes);
    std::size_t memoryTarget()const noexcept{return memoryTarget_;}
    MemoryStats memoryStats()const noexcept;
    void trimMemory();
    // 0 chooses up to four CPU workers, 1 forces sequential rendering, max 8.
    void setRenderWorkers(unsigned workers);
    unsigned renderWorkers() const noexcept{return renderWorkers_;}
    // Bounds the cached piece images; one complete preview frame is separate.
    // Set zero to disable both piece and final frame caches.
    void setRenderCacheBudget(std::size_t bytes);
    void clearRenderCache() noexcept;
    RenderStats renderStats() const noexcept;
    void resetRenderStats() noexcept;
    void exportPng(const std::filesystem::path& destination);
    // Reset only the active catalogue; preserve the other mode.
    void resetCurrentMode();
    void resetEffects();
    void removeTextures();
    void applyLightPreset(LightPreset preset);
    AvatarExport exportPair(const std::filesystem::path& directory,std::string_view stem);
    void seedRandom(std::uint32_t seed);
    PaletteDraw randomize();
    std::string randomColors();
    void saveProject(const std::filesystem::path& destination) const;
    ProjectLoadReport loadProject(const std::filesystem::path& source);
private:
    struct Key {
        Mode mode;
        Category category;
        std::filesystem::path filename;
        bool operator<(const Key& other) const;
    };
    struct Loaded { Piece piece; bool edited{false}; bool maskReady{false}; };
    std::filesystem::path projectRoot_;
    Catalog catalog_;
    int size_;
    Mode mode_{Mode::Portrait};
    std::array<CharacterState,2> states_;
    std::map<Key,Loaded> loaded_;
    std::map<Key,Finish> finishes_;
    CharacterState& current();
    Loaded& load(Category category);
    Loaded& load(Mode mode,Category category,int ordinal);
    Loaded& loadEditable(Mode mode,Category category,int ordinal);
    void prepareEditable(Loaded& loaded,Mode mode,Category category,int ordinal);
    struct ShuffleBag {std::vector<int> remaining;int last{-1},theme{-1};};
    std::array<ShuffleBag,2> bags_;
    std::mt19937 rng_{std::random_device{}()};
    void prune();
    void validateSelection(Mode mode,const CharacterState& state);
    struct MaterialSignature {
        Mode mode{};
        int ordinal{};
        int resolution{};
        std::uint64_t sourceRevision{};
        Palette palette;
        EyeSettings eyes;
        Effects effects;
        Finish finish;
        bool enabled{};
        std::array<std::uint64_t,3> casters{};
        bool operator==(const MaterialSignature&) const = default;
    };
    struct CachedPiece {
        MaterialSignature signature;
        Rect bounds;
        std::optional<Image> material,painted;
        std::array<std::uint64_t,6> paintStamp{};
        std::uint64_t lastUsed{};
    };
    struct FrameSignature {
        Mode mode{};
        int resolution{};
        CharacterState state;
        std::array<Finish,categoryCount> finishes{};
        std::array<std::array<std::uint64_t,6>,categoryCount> stamps{};
        bool operator==(const FrameSignature&) const=default;
    };
    struct CachedFrame {FrameSignature signature;Image image;};
    std::array<std::optional<CachedPiece>,categoryCount> renderCache_;
    std::optional<CachedFrame> frameCache_;
    std::size_t cacheBudget_{64u*1024u*1024u};
    unsigned renderWorkers_{};
    std::size_t memoryTarget_{256u*1024u*1024u};
    std::uint64_t cacheClock_{};
    RenderStats renderStats_;
    std::size_t pieceCacheBytes() const noexcept;
    void trimCache();
    Image renderAtSize(int resolution,Category draftCategory=Category::Body,Channel draftChannel=Channel::Drawing,const SurfaceDraft* draft=nullptr);
};
}
