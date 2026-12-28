#pragma once

#include "avatar/paint.hpp"
#include <array>
#include <filesystem>
#include <map>
#include <string_view>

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
};
struct Palette {
    Pixel skin{242,198,168,255},hair{155,98,72,255},iris{96,154,176,255},
          brow{121,81,62,255},accessory{234,161,189,255},hairExtra{255,202,235,255},
          hairExtra2{202,248,255,255},clothWhite{255,255,255,255},
          shoeDetail{231,163,204,255},background{255,255,255,255};
    ThreeColors outfit,upper,lower,shoe{{194,177,215,255},{245,198,211,255},{237,225,201,255}};
    bool linkBrows{true};
};
struct CharacterState {
    std::array<int,categoryCount> selected{};
    Palette palette;
    bool backgroundOn{false},browsInFront{true},rawPreview{false},effectsEnabled{true};
};
struct MaterialImage {
    Image image;
    std::vector<std::uint8_t> editableMask;
};
// CPU port of the original shader's palette/material classification.
// Eyes use their flat iris color in this migration phase.
MaterialImage recolor(const Image& image,Mode mode,Category category,int ordinal,const Palette& palette);

class CharacterEngine {
public:
    explicit CharacterEngine(const std::filesystem::path& projectRoot,int canvasSize=2000);
    const Catalog& catalog() const noexcept {return catalog_;}
    Mode mode() const noexcept {return mode_;}
    void switchMode(Mode mode);
    const CharacterState& state() const;
    Palette& palette();
    void setBackground(bool enabled);
    void setBrowsInFront(bool enabled);
    void setRawPreview(bool enabled);
    void setEffectsEnabled(bool enabled);
    void select(Category category,int ordinal);
    int selected(Category category) const;
    // Returns editable data for the current piece. Its paint is retained when
    // switching pieces/modes; references remain valid for edited pieces.
    Piece& edit(Category category);
    Image render();
    void exportPng(const std::filesystem::path& destination);
private:
    struct Key {
        Mode mode;
        Category category;
        std::filesystem::path filename;
        bool operator<(const Key& other) const;
    };
    struct Loaded { Piece piece; bool edited{false}; };
    Catalog catalog_;
    int size_;
    Mode mode_{Mode::Portrait};
    std::array<CharacterState,2> states_;
    std::map<Key,Loaded> loaded_;
    CharacterState& current();
    Loaded& load(Category category);
    void prune();
};
}
