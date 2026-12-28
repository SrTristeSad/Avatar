#pragma once
#include "avatar/character.hpp"
#include <optional>

namespace avatar {
// Platform-independent controller shared by native frontends. The window
// supplies viewport coordinates; project strokes always use native pixels.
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
    unsigned colorCount()const noexcept;
    Pixel color(unsigned slot)const;
    void setColor(unsigned slot,Pixel color);
    bool canPaint()const;
    bool strokeActive()const noexcept{return strokeLayer_!=nullptr;}
    // Reject down events outside the artwork, clamp captured motion to it.
    bool beginStroke(Rect viewport,int x,int y,float pressure=1);
    void appendStroke(Rect viewport,int x,int y,float pressure=1);
    void endStroke();
    void cancelStroke();
    bool undo();
    bool redo();
    void stampImage(const std::filesystem::path& png);
    void setLayerOpacity(float value);
    float layerOpacity()const;
    bool dirty()const noexcept{return dirty_;}
    void markDirty()noexcept{dirty_=true;}
    void save(const std::filesystem::path& path);
    ProjectLoadReport open(const std::filesystem::path& path);
private:
    Pixel& paletteSlot(unsigned slot);
    Point point(Rect viewport,int x,int y,float pressure)const;
    Layer& layer();
    CharacterEngine engine_;
    Category category_{Category::Outfit};
    Channel channel_{Channel::Drawing};
    Brush brush_{makeBrushPreset("ink",{40,35,45,255})};
    Layer* strokeLayer_{};
    bool dirty_{false};
};
}
