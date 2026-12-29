#pragma once

#include <cstddef>
#include <array>
#include <cstdint>
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <span>
#include <vector>
#include <utility>

namespace avatar {

// Straight-alpha RGBA8 pixels, coordinates in native artwork pixels.
struct Pixel {
    std::uint8_t r{}, g{}, b{}, a{};
    bool operator==(const Pixel&) const = default;
};

struct Rect {
    int x0{},y0{},x1{},y1{}; // Half-open bounds in canvas coordinates.
    int width() const noexcept {return x1-x0;}
    int height() const noexcept {return y1-y0;}
    bool empty() const noexcept {return x0>=x1||y0>=y1;}
    bool operator==(const Rect&) const = default;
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
    Rect alphaBounds() const noexcept;
private:
    int width_, height_;
    std::vector<Pixel> pixels_;
};

enum class Blend { Normal = 1, Multiply, Overlay, SoftLight, Screen, Add };
enum class Channel { Drawing, Texture, Shadow, Light };

struct Point { float x{}, y{}, pressure{1}; };

enum class BrushTip { Round, Square, Diamond, ImageMask, ImageColor };
enum class ImageBrushMode { AlphaMask, LuminanceMask, ColorStamp };

// Immutable shared artwork: copies of a brush or stroke share its source.
class BrushImage {
public:
    static constexpr int maxDimension=512;
    BrushImage()=default;
    explicit BrushImage(Image image);
    const Image* get() const noexcept {return image_.get();}
    bool operator==(const BrushImage& other) const;
private:
    std::shared_ptr<const Image> image_;
};
enum class BrushTexture { Solid, Grain, Chalk, Fabric };
enum class PressureCurve { Linear, Soft, Firm };

struct Brush {
    Pixel color{0, 0, 0, 255};
    float size{32};          // Diameter in artwork pixels.
    float softness{0.15f};   // Fraction of radius with feathered edge.
    float flow{1};
    bool erase{false};
    bool usePressure{true};
    BrushTip tip{BrushTip::Round};
    float aspect{1};        // Minor/major axis ratio.
    float rotation{0};      // Degrees clockwise in canvas coordinates.
    float spacing{.15f};    // Fraction of pressure-adjusted diameter.
    PressureCurve pressureCurve{PressureCurve::Linear};
    float sizePressure{1}, flowPressure{1};
    BrushTexture texture{BrushTexture::Solid};
    float textureAmount{0};
    std::uint32_t textureSeed{0};
    BrushImage image{};
    bool operator==(const Brush&) const = default;
};

struct BrushPreset { std::string_view id, label; Brush brush; };
std::span<const BrushPreset> brushPresets() noexcept;
Brush makeBrushPreset(std::string_view id, Pixel color);
// Normalize brush values exactly as the rasterizer does, without painting.
Brush normalizeBrush(Brush brush);
Brush makeImageBrush(Image image, ImageBrushMode mode, Pixel color={0,0,0,255});

struct FillSpan {int y{},x0{},x1{};bool operator==(const FillSpan&)const=default;}; // Half-open runs
inline constexpr std::size_t maxFillSpans=65536,maxLayerFillSpans=262144;
struct FillOptions {int tolerance{16};bool contiguous{true};float opacity{1};bool erase{false};};
std::vector<FillSpan> findFillSpans(const Image& reference,std::span<const std::uint8_t> mask,
                                    int x,int y,int tolerance,bool contiguous=true);
// Immutable run mask shared by every stroke painted under the same selection.
class SelectionMask {
public:
    SelectionMask(int width,int height,std::vector<FillSpan> runs,std::vector<std::uint8_t> coverage={});
    int width()const noexcept{return width_;}
    int height()const noexcept{return height_;}
    const std::vector<FillSpan>& spans()const noexcept{return runs_;}
    std::span<const FillSpan> row(int y)const noexcept;
    bool contains(int x,int y)const noexcept;
    std::uint8_t coverage(int x,int y)const noexcept;
    bool hasCoverage()const noexcept{return !coverage_.empty();}
    const std::vector<std::uint8_t>& coverages()const noexcept{return coverage_;}
    std::size_t coverageBytes()const noexcept{return coverage_.size()+offsets_.size()*sizeof(std::uint32_t);}
    std::size_t pixelCount()const noexcept{return pixels_;}
private:
    int width_,height_;
    std::vector<FillSpan> runs_;
    std::vector<std::uint32_t> rows_;
    std::vector<std::uint32_t> offsets_;
    std::vector<std::uint8_t> coverage_;
    std::size_t pixels_{};
};
using SelectionPtr=std::shared_ptr<const SelectionMask>;
enum class SelectionMode { Replace, Add, Subtract, Intersect };
SelectionPtr rectangleSelection(int width,int height,Rect area);
SelectionPtr combineSelection(SelectionPtr current,SelectionPtr incoming,SelectionMode mode);
SelectionPtr invertSelection(const SelectionMask& mask);
enum class SelectionRefinement { Grow, Shrink, Smooth };
SelectionPtr refineSelection(const SelectionMask& mask,SelectionRefinement operation,int radius);
inline constexpr std::size_t maxSoftSelectionPixels=4*1024*1024,maxLayerSelectionCoverage=32*1024*1024;
SelectionPtr featherSelection(const SelectionMask& mask,int radius);
SelectionPtr polygonSelection(int width,int height,std::span<const Point> polygon);
Rect selectionBounds(const SelectionMask& mask)noexcept;
enum class TransformSampling { Nearest, Bilinear };
struct SelectionTransform {
    float dx{},dy{},angle{},scaleX{1},scaleY{1};
    TransformSampling sampling{TransformSampling::Nearest};
};
enum class TransformHandle { TopLeft, TopRight, BottomRight, BottomLeft, Rotate };
SelectionTransform dragTransformHandle(const SelectionMask& mask,SelectionTransform initial,TransformHandle handle,Point start,Point current);
SelectionPtr transformedSelection(const SelectionMask& mask,SelectionTransform transform);
std::vector<Point> transformOutline(const SelectionMask& mask,SelectionTransform transform);
// An immutable crop of channel paint, not a copy of the original clothing artwork.
inline constexpr std::size_t maxPatchPixels=4*1024*1024,maxLayerPatchBytes=64*1024*1024,maxProjectPatchBytes=128*1024*1024;
struct RasterPatch {
    std::shared_ptr<const Image> image;
    int x{},y{};
};
enum class SurfaceMode { Linear, Radial, Stripes, Checker, Dots, ImagePattern, Woven, Twill, Knit };
inline constexpr float maxSurfaceLength=16384.f;
struct SurfaceStyle {
    SurfaceMode mode{SurfaceMode::Linear};
    Pixel first{0,0,0,255},second{0,0,0,0};
    float opacity{1};
    BrushImage image{};
};
// Normalize settings independently of the project/history.
SurfaceStyle normalizeSurfaceStyle(SurfaceStyle style);
struct SurfaceGeometry {float length{64},angle{};bool precise{};}; // Degrees clockwise, native pixels.
SurfaceGeometry normalizeSurfaceGeometry(SurfaceGeometry geometry);
Point surfaceEndpoint(Point origin,SurfaceGeometry geometry);
SurfaceGeometry surfaceGeometryFromAxis(Point start,Point end,bool precise=false);
struct SurfacePaint {
    SurfaceStyle style;
    Point start,end;
    Rect area;
};
// Small material swatch, same sampler as the native rasterizer.
Image surfacePreview(const SurfaceStyle& style,int width=240,int height=64);
struct StrokeSymmetry { bool vertical{},horizontal{}; float axisX{},axisY{}; };
struct Stroke { Brush brush; std::vector<Point> points; std::vector<FillSpan> fill{}; SelectionPtr selection{}; std::optional<SelectionTransform> transform{}; std::optional<RasterPatch> patch{}; bool eraseSelection{}; std::optional<StrokeSymmetry> symmetry{}; std::optional<SurfacePaint> surface{}; };

struct PieceKey {
    std::string catalog; // Retrato / corpo_inteiro
    int category{};
    int id{};            // Stable asset ID.
    bool operator<(const PieceKey& other) const;
};

namespace detail {
// Sparse, fixed-size pixel blocks. The optional flat view exists only for
// compatibility with callers explicitly requesting Layer::raster().
class TiledRaster {
    struct Block;
public:
    static constexpr int tileSize=64;
    TiledRaster(int width,int height);
    int width() const noexcept{return width_;}
    int height() const noexcept{return height_;}
    Pixel at(int x,int y) const noexcept; // Internal valid canvas coordinates.
    void set(int x,int y,Pixel pixel);
    void clear() noexcept;
    const Image& snapshot() const;
    std::size_t allocatedBytes() const noexcept;
    std::size_t tileCount() const noexcept{return occupied_;}
    std::vector<Rect> tileBounds() const;
    struct Change{
        std::size_t index{};
        std::shared_ptr<Block> before,after;
    };
    struct Delta{
        std::vector<Change> changes;
        std::size_t bytes() const noexcept;
    };
    void beginDelta(std::size_t budget);
    std::optional<Delta> finishDelta();
    void applyDelta(const Delta& delta,bool forward);
    TiledRaster sharedBlocks()const; // No flattened view or delta bookkeeping.
    std::size_t recordingBytes() const noexcept;
private:
    struct Block {
        std::array<Pixel,tileSize*tileSize> pixels{};
        std::size_t nonzero{};
    };
    std::size_t index(int x,int y) const noexcept;
    static std::size_t offset(int x,int y) noexcept;
    int width_,height_,columns_,rows_;
    // Shared blocks preserve value semantics via copy-on-write.
    std::vector<std::shared_ptr<Block>> blocks_;
    std::size_t occupied_{};
    mutable std::optional<Image> flat_;
    std::optional<Delta> recording_;
    std::vector<std::uint8_t> touched_;
    std::size_t recordLimit_{};
    void record(std::size_t index,const std::shared_ptr<Block>& before);
    void refreshFlatBlock(std::size_t index);
};
} // namespace detail

// Immutable, sparse pre-operation raster for editing the last material.
class SurfaceEditBase {
    friend class Layer;
    friend class Piece;
    detail::TiledRaster raster_;
    Rect bounds_;
    std::uint64_t revision_;
    SurfaceEditBase(detail::TiledRaster raster,Rect bounds,std::uint64_t revision):
        raster_(std::move(raster)),bounds_(bounds),revision_(revision){}
};
struct SurfaceDraft {
    SurfacePaint paint;
    SelectionPtr selection;
    const SurfaceEditBase* replacing{}; // Synchronous preview only.
};

struct HistoryStats {
    std::size_t cachedUndo{},cachedRedo{},replayedUndo{},replayedRedo{},cachedCancel{},replayedCancel{};
};

class Layer {
public:
    Layer(int width, int height, Blend blend);
    void setOpacity(float value);
    // Optional whole-channel mask color. Does not modify stored strokes.
    void setTint(std::optional<Pixel> color) noexcept;
    const std::optional<Pixel>& tint()const noexcept{return tint_;}
    void clearPainting();
    void setBlur(float value);
    float blur() const noexcept {return blur_;}
    float opacity() const noexcept { return opacity_; }
    void setBlend(Blend value) noexcept;
    Blend blend() const noexcept { return blend_; }
    void setVisible(bool value) noexcept;
    bool visible() const noexcept { return visible_; }

    // Each call is one undoable stroke. Source pixels stay untouched.
    void paint(Stroke stroke);
    void beginStroke(Brush brush,Point point,SelectionPtr selection={},std::optional<StrokeSymmetry> symmetry={});
    void appendPoint(Point point);
    void appendPoints(std::span<const Point> points);
    void endStroke();
    void cancelStroke();
    bool strokeActive() const noexcept {return active_.has_value();}
    bool undo();
    bool redo();
    bool canEditLastSurface()const noexcept{return !active_&&visible_&&!history_.empty()&&history_.back().surface.has_value();}
    std::optional<SurfaceEditBase> prepareSurfaceEdit()const;
    bool replaceLastSurface(const SurfaceEditBase& base,SurfaceStyle style,Point start,Point end);
    bool transformSelection(SelectionPtr selection,SelectionTransform transform);
    SelectionPtr selectAlpha()const;
    bool eraseSelected(SelectionPtr selection);
    std::optional<RasterPatch> copySelection(SelectionPtr selection={})const;
    bool pastePatch(RasterPatch patch);
    std::size_t rasterPatchBytes()const noexcept;
    std::size_t selectionCoverageBytes()const noexcept;
    // Synchronous, temporary raster substitution. The render callback must be read-only;
    // committed history and pixels are restored even if rendering throws.
    Image previewTransform(SelectionPtr selection,SelectionTransform transform,const std::function<Image()>& render);
    bool canUndo() const noexcept{return !history_.empty();}
    bool canRedo() const noexcept{return !redo_.empty();}
    // Cache only changes to blocks; eviction never removes editable strokes.
    void setHistoryCacheBudget(std::size_t bytes);
    std::size_t historyCacheBudget() const noexcept{return historyBudget_;}
    std::size_t historyCacheBytes() const noexcept{return historyBytes_+raster_.recordingBytes();}
    void trimHistoryCacheTo(std::size_t bytes);
    HistoryStats historyStats() const noexcept{return historyStats_;}
    // Full-size compatibility view, allocated only when explicitly requested.
    const Image& raster() const;
    Pixel pixelAt(int x,int y) const; // Read a pixel without a full-size view.
    std::size_t allocatedRasterBytes() const noexcept;
    std::size_t allocatedTileCount() const noexcept{return raster_.tileCount();}
    const std::vector<Stroke>& strokes() const noexcept { return history_; }
    std::uint64_t revision() const noexcept {return revision_;}
    Rect affectedBounds() const noexcept {return affected_;}

private:
    void rebuild();
    void beginDelta();
    void remember(std::size_t index,std::optional<detail::TiledRaster::Delta> delta,Rect before);
    void discardRedoDeltas(std::size_t index);
    void trimHistoryCache();
    struct CachedDelta{detail::TiledRaster::Delta delta;Rect before,after;};
    void include(const Brush& brush,Point point,const StrokeSymmetry* symmetry=nullptr);
    void include(const Stroke& stroke);
    void checkSelectionBudget(const SelectionPtr& selection)const;
    void checkPatchBudget(const std::optional<RasterPatch>& patch)const;
    void changed() noexcept;
    friend class Piece;
    detail::TiledRaster raster_;
    Blend blend_;
    float opacity_{1},blur_{0};
    bool visible_{true};
    std::optional<Pixel> tint_;
    std::vector<Stroke> history_, redo_;
    std::optional<Stroke> active_;
    std::map<std::size_t,CachedDelta> historyCache_;
    std::size_t historyBudget_{4*1024*1024},historyBytes_{};
    HistoryStats historyStats_;
    Rect activeBefore_;
    Rect affected_;
    std::size_t committedPoints_{},committedFillSpans_{};
    std::uint64_t revision_{};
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
    void clearWeave() noexcept;
    const std::optional<Weave>& weave() const noexcept { return weave_; }
    Image render() const;
    Image renderOn(const Image& recolored) const;
    Image renderRegion(const Image& recolored,int x,int y) const;
    Image renderPreviewRegion(const Image& recolored,int x,int y,int width,int height) const;
    Image renderSurfacePreviewRegion(const Image& recolored,int x,int y,int width,int height,Channel channel,const SurfaceDraft& draft) const;
    std::size_t editableMaskBytes()const noexcept{return editableMask_.size();}

    Rect sourceBounds() const noexcept {return sourceBounds_;}
    void setEditableMask(std::vector<std::uint8_t> mask);
    SelectionPtr selectRegion(Channel channel,int x,int y,int tolerance,bool contiguous)const;
    bool paintSurface(Channel channel,SurfaceStyle style,Point start,Point end,SelectionPtr selection={});
    bool floodFill(Channel channel,int x,int y,Pixel color,FillOptions options,SelectionPtr selection={});
    std::array<std::uint64_t,6> renderStamp() const noexcept;
private:
    Image fillReference(Channel channel)const;
    Image renderSampledRegion(const Image& recolored,int x,int y,int width,int height,Channel channel,const SurfaceDraft* draft) const;
    Image source_;
    // Optional material coverage, 0 = protected, 255 = editable.
    std::vector<std::uint8_t> editableMask_;
    std::map<Channel, Layer> layers_;
    std::optional<Weave> weave_;
    Rect sourceBounds_;
    SelectionPtr surfaceMask_; // Hard silhouette support shared across material operations.
    std::uint64_t sourceRevision_{},weaveRevision_{};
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
void compositeOverAt(Image& destination,const Image& source,int x,int y);
void compositeOverBounds(Image& destination,const Image& source,Rect bounds);

// Generate an editable, repeatable weave texture for a piece.
Image weaveTexture(int width, int height, Pixel color, float spacing, float intensity);

// Apply a texture image to a copy without changing original alpha.
// The caller supplies the material mask (empty means all visible pixels).
Image applyTexture(const Image& source, const Image& texture, Blend blend,
                   float opacity, const std::vector<std::uint8_t>& mask = {});

} // namespace avatar
