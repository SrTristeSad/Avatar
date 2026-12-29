#pragma once
#include "avatar/character.hpp"
#include <optional>

namespace avatar {
// View-only transform; zoom/pan never change project coordinates.
class CanvasViewport {
public:
    void setArea(int width,int height);
    void reset()noexcept;
    void zoomAt(int x,int y,double factor);
    void panBy(int dx,int dy)noexcept;
    double zoom()const noexcept{return zoom_;}
    Rect artwork()const noexcept;
private:
    void clampPan()noexcept;
    int width_{1},height_{1};
    double zoom_{1},panX_{},panY_{};
};
// Crop transparent margins, fit aspect ratio and filter premultiplied colors.
Image makeThumbnail(const Image& image,int size);

// Platform-independent controller shared by native frontends. The window
// supplies viewport coordinates; project strokes always use native pixels.
enum class EyeSide { Left, Right };
enum class PaletteField { Skin, Hair, Iris, Brow, Outfit1, Outfit2, Outfit3, Accessory, Blush, IrisRight,
    Line, Background, HairExtra, HairExtra2, ClothWhite, Shoe1, Shoe2, Shoe3, ShoeDetail,
    Upper1, Upper2, Upper3, Lower1, Lower2, Lower3, Shadow };
inline constexpr int paletteFieldCount=26;
Pixel paletteColor(const Palette& palette,PaletteField field);
Pixel parseHexColor(std::string_view text);
const std::array<int,38>& eyeStyleIds() noexcept;
std::optional<Pixel> suggestedEyeColor(int style) noexcept;

struct CanvasSample { int x{},y{};float pressure{1}; };
enum class PaintTool { Freehand, Line, Rectangle, Ellipse, Stamp, Eyedropper, Fill, SelectRectangle, MagicWand, Lasso, TransformMove, Surface };
enum class GuideMode { None, Grid, Horizontal, Vertical, Diagonal45 };
struct DrawingAssist {
    GuideMode guide{GuideMode::None};
    float gridSpacing{32};
    int stabilization{};
    bool showGuides{true},verticalSymmetry{},horizontalSymmetry{};
    float axisX{.5f},axisY{.5f}; // Fractions of native canvas size.
};
struct SurfacePreset {std::string name;SurfaceStyle style;SurfaceGeometry geometry;};
inline constexpr std::size_t maxCustomMaterials=64,maxMaterialImageBytes=8*1024*1024;
std::span<const SurfacePreset> builtInSurfacePresets();

// Geometric tools produce ordinary editable strokes in native pixel coordinates.
std::vector<Point> shapePath(PaintTool tool,Point start,Point end);

class EditorSession {
public:
    explicit EditorSession(const std::filesystem::path& root,int size=2000);
    EditorSession(const EditorSession&)=delete;
    EditorSession& operator=(const EditorSession&)=delete;
    CharacterEngine& engine() noexcept{return engine_;}
    const CharacterEngine& engine()const noexcept{return engine_;}
    Category category()const noexcept{return category_;}
    Channel channel()const noexcept{return channel_;}
    Brush& brush()noexcept{return brush_;}
    const Brush& brush()const noexcept{return brush_;}
    void setCategory(Category category);
    void setChannel(Channel channel);
    void setMode(Mode mode);
    void select(int ordinal);
    void usePreset(std::string_view id);
    void resetBrush();
    void saveBrushPreferences(const std::filesystem::path& path)const;
    void loadBrushPreferences(const std::filesystem::path& path);
    void copyBrushPreferencesFrom(const EditorSession& other);
    void toggleEraser();
    std::size_t activePresetIndex()const noexcept{return activePreset_;}
    bool hasImageBrush()const noexcept{return imageBrush_.has_value()||brush_.image.get();}
    void useImageBrush();
    Image brushPreview(int width=240,int height=64)const;
    int previewResolution(int requested,bool adaptive=true)const;
    unsigned colorCount()const noexcept;
    Pixel color(unsigned slot)const;
    void setColor(unsigned slot,Pixel color);
    bool canPaint()const;
    void setPaletteColor(PaletteField field,Pixel color);
    void resetAvatar();
    void resetEffects();
    bool clearLayerPainting();
    std::optional<Pixel> layerTint()const;
    void setLayerTint(std::optional<Pixel> value);
    AvatarExport exportPair(const std::filesystem::path& directory,std::string_view stem);
    PaintTool paintTool()const noexcept{return paintTool_;}
    void setPaintTool(PaintTool tool);
    bool strokeActive()const noexcept{return strokeLayer_!=nullptr||pendingShape_.has_value();}
    bool shapeActive()const noexcept{return pendingShape_.has_value();}
    std::vector<Point> shapePreview()const;
    bool pickBrushColor(Rect viewport,int x,int y,int previewSize);
    FillOptions& fillOptions()noexcept{return fillOptions_;}
    const FillOptions& fillOptions()const noexcept{return fillOptions_;}
    const SurfaceStyle& surfaceStyle()const noexcept{return surfaceStyle_;}
    void setSurfaceStyle(SurfaceStyle style);
    SurfaceGeometry surfaceGeometry()const noexcept{return surfaceGeometry_;}
    void setSurfaceGeometry(SurfaceGeometry geometry);
    const std::vector<SurfacePreset>& customMaterials()const noexcept{return materials_;}
    void useMaterialPreset(std::size_t index);
    std::size_t saveCustomMaterial(std::string name);
    bool removeCustomMaterial(std::size_t index);
    void copyMaterialLibraryFrom(const EditorSession& other);
    void saveMaterialLibrary(const std::filesystem::path& path)const;
    void loadMaterialLibrary(const std::filesystem::path& path);
    void importSurfaceImage(const std::filesystem::path& png);
    bool canEditLastSurface()const;
    bool beginSurfaceEdit();
    bool editingSurface()const noexcept{return surfaceEdit_.has_value();}
    bool applySurfaceEdit();
    void cancelSurfaceEdit();
    std::optional<SurfaceDraft> pendingSurface()const;
    Image renderSurfacePreview(int size);
    bool fillAt(Rect viewport,int x,int y);
    const SelectionPtr& selection()const noexcept{return selection_;}
    SelectionMode selectionMode()const noexcept{return selectionMode_;}
    void setSelectionMode(SelectionMode mode);
    bool wandAt(Rect viewport,int x,int y);
    bool transformCurrentSelection(SelectionTransform transform);
    Image renderTransformPreview(int size,SelectionTransform transform);
    bool beginTransformDrag(Rect viewport,int x,int y,SelectionTransform initial={},std::optional<TransformHandle> handle={});
    std::optional<SelectionTransform> pendingSelectionTransform()const noexcept;
    void selectAll();
    void clearSelection();
    void invertCurrentSelection();
    bool refineCurrentSelection(SelectionRefinement operation,int radius);
    bool featherCurrentSelection(int radius);
    bool selectCurrentAlpha();
    bool deleteCurrentSelection();
    bool cutCurrentSelection();
    bool copyCurrentSelection();
    bool pasteClipboard();
    bool hasClipboard()const noexcept{return clipboard_.has_value();}
    Rect clipboardBounds()const noexcept;
    // Reject down events outside the artwork, clamp captured motion to it.
    const DrawingAssist& drawingAssist()const noexcept{return assist_;}
    void setDrawingAssist(DrawingAssist assist);
    bool beginStroke(Rect viewport,int x,int y,float pressure=1);
    void appendStroke(Rect viewport,int x,int y,float pressure=1);
    void appendStroke(Rect viewport,std::span<const CanvasSample> samples);
    void endStroke();
    void cancelStroke();
    bool undo();
    bool redo();
    void stampImage(const std::filesystem::path& png,ImageBrushMode mode=ImageBrushMode::ColorStamp);
    bool canUndo()const;
    bool canRedo()const;
    float layerBlur()const;
    bool layerVisible()const;
    void setLayerBlur(float value);
    void setLayerVisible(bool value);
    void setLayerOpacity(float value);
    float layerOpacity()const;
    Blend layerBlend()const;
    void setLayerBlend(Blend blend);
    Image assetThumbnail(int ordinal,int size=80);
    Image assetThumbnail(Category category,int ordinal,int size=80);
    void selectEyeShape(int ordinal);
    int eyeStyle(EyeSide side)const noexcept;
    Pixel eyeColor(EyeSide side)const noexcept;
    void setEyeStyle(EyeSide side,int style);
    void setEyeColor(EyeSide side,Pixel color);
    void setHeterochromia(bool enabled);
    void setEyePupil(float value);
    void setEyeShine(float value);
    void resetEyes();
    Image eyeThumbnail(EyeSide side,int style,int size=64)const;
    std::size_t thumbnailCacheEntries()const noexcept{return thumbnails_.size();}
    bool dirty()const noexcept{return dirty_;}
    void markDirty()noexcept{dirty_=true;}
    void save(const std::filesystem::path& path);
    ProjectLoadReport open(const std::filesystem::path& path);
private:
    Pixel& paletteSlot(unsigned slot);
    Point point(Rect viewport,int x,int y,float pressure)const;
    Layer& layer();
    const Layer* existingLayer()const;
    void rememberBrush();
    CharacterEngine engine_;
    Category category_{Category::Outfit};
    Channel channel_{Channel::Drawing};
    Brush brush_{makeBrushPreset("ink",{40,35,45,255})};
    std::size_t activePreset_{};
    std::size_t previousPaintPreset_{};
    std::map<std::size_t,Brush> modifiedPresets_;
    std::optional<Brush> imageBrush_,imageDefault_;
    PaintTool paintTool_{PaintTool::Freehand};
    DrawingAssist assist_;
    Point guideAnchor_{},filteredPoint_{},lastRaw_{};
    Point constrain(Point p,Point anchor,bool directional)const;
    std::optional<StrokeSymmetry> symmetry()const;
    FillOptions fillOptions_;
    SurfaceStyle surfaceStyle_;
    SurfaceGeometry surfaceGeometry_;
    std::vector<SurfacePreset> materials_;
    static void validateMaterials(std::vector<SurfacePreset>& materials);
    struct SurfaceEditing {SurfaceEditBase base;SurfacePaint paint;SelectionPtr selection;SurfaceStyle previousStyle;SurfaceGeometry previousGeometry;};
    std::optional<SurfaceEditing> surfaceEdit_;
    SelectionMode selectionMode_{SelectionMode::Replace};
    SelectionPtr selection_;
    std::optional<RasterPatch> clipboard_;
    struct PendingShape {
        Brush brush;Point start,end;SelectionPtr selection;
        std::optional<SelectionTransform> initialTransform{},currentTransform{};
        std::optional<TransformHandle> handle{};
        std::optional<SurfaceStyle> surface{};
    };
    std::optional<PendingShape> pendingShape_;
    std::vector<Point> lassoPath_;
    void appendLasso(Point p);
    Point transformPoint(Rect viewport,int x,int y)const;
    Layer* strokeLayer_{};
    bool dirty_{false};
    struct Thumb{std::filesystem::path path;int size;Image image;std::uint64_t used;};
    std::vector<Thumb> thumbnails_;
    std::uint64_t thumbnailClock_{};
};
}
