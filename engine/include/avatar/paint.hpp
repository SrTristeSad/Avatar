#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace avatar {

// Straight-alpha RGBA8 pixels, coordinates in native artwork pixels.
struct Pixel {
    std::uint8_t r{}, g{}, b{}, a{};
    bool operator==(const Pixel&) const = default;
};

class Image {
public:
    Image(int width, int height, Pixel fill = {});
    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }
    Pixel& at(int x, int y);
    const Pixel& at(int x, int y) const;
    const std::vector<Pixel>& pixels() const noexcept { return pixels_; }
    Pixel* data() noexcept { return pixels_.data(); }
    const Pixel* data() const noexcept { return pixels_.data(); }
private:
    int width_, height_;
    std::vector<Pixel> pixels_;
};

enum class Blend { Normal = 1, Multiply, Overlay, SoftLight, Screen, Add };
enum class Channel { Drawing, Texture, Shadow, Light };

struct Point { float x{}, y{}, pressure{1}; };

struct Brush {
    Pixel color{0, 0, 0, 255};
    float size{32};          // Diameter in artwork pixels.
    float softness{0.15f};   // Fraction of radius with feathered edge.
    float flow{1};
    bool erase{false};
    bool usePressure{true};
};

struct Stroke { Brush brush; std::vector<Point> points; };

struct PieceKey {
    std::string catalog; // Retrato / corpo_inteiro
    int category{};
    int id{};            // Stable asset ID.
    bool operator<(const PieceKey& other) const;
};

class Layer {
public:
    Layer(int width, int height, Blend blend);
    void setOpacity(float value);
    void setBlur(float value);
    float blur() const noexcept {return blur_;}
    float opacity() const noexcept { return opacity_; }
    void setBlend(Blend value) noexcept { blend_ = value; }
    Blend blend() const noexcept { return blend_; }
    void setVisible(bool value) noexcept { visible_ = value; }
    bool visible() const noexcept { return visible_; }

    // Each call is one undoable stroke. Source pixels stay untouched.
    void paint(Stroke stroke);
    void beginStroke(Brush brush,Point point);
    void appendPoint(Point point);
    void endStroke();
    void cancelStroke();
    bool strokeActive() const noexcept {return active_.has_value();}
    bool undo();
    bool redo();
    const Image& raster() const noexcept { return raster_; }
    const std::vector<Stroke>& strokes() const noexcept { return history_; }

private:
    void rebuild();
    Image raster_;
    Blend blend_;
    float opacity_{1},blur_{0};
    bool visible_{true};
    std::vector<Stroke> history_, redo_;
    std::optional<Stroke> active_;
};

struct Weave {
    Pixel color{40,40,40,255};
    float spacing{4}, intensity{0.5f}, opacity{1};
    Blend blend{Blend::Multiply};
};

class Piece {
public:
    explicit Piece(Image source, std::vector<std::uint8_t> editableMask = {});
    const Image& source() const noexcept { return source_; }
    Layer& layer(Channel channel);
    const Layer& layer(Channel channel) const;
    const std::map<Channel,Layer>& layers() const noexcept {return layers_;}
    void setWeave(Weave settings);
    void clearWeave() noexcept { weave_.reset(); }
    const std::optional<Weave>& weave() const noexcept { return weave_; }
    Image render() const;
    Image renderOn(const Image& recolored) const;
private:
    Image source_;
    // Optional material coverage, 0 = protected, 255 = editable.
    std::vector<std::uint8_t> editableMask_;
    std::map<Channel, Layer> layers_;
    std::optional<Weave> weave_;
};

class PaintEngine {
public:
    Piece& addPiece(PieceKey key, Image source, std::vector<std::uint8_t> editableMask = {});
    Piece& piece(const PieceKey& key);
    const Piece& piece(const PieceKey& key) const;
private:
    std::map<PieceKey, Piece> pieces_;
};

// Composite a rendered piece over a transparent or opaque avatar canvas.
void compositeOver(Image& destination, const Image& source);

// Generate an editable, repeatable weave texture for a piece.
Image weaveTexture(int width, int height, Pixel color, float spacing, float intensity);

// Apply a texture image to a copy without changing original alpha.
// The caller supplies the material mask (empty means all visible pixels).
Image applyTexture(const Image& source, const Image& texture, Blend blend,
                   float opacity, const std::vector<std::uint8_t>& mask = {});

} // namespace avatar
