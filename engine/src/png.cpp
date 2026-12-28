#include "avatar/png.hpp"
#include <png.h>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace avatar {
namespace {
struct Png {
    png_image image{};
    Png() { image.version = PNG_IMAGE_VERSION; }
    ~Png() { png_image_free(&image); }
    Png(const Png&) = delete;
    Png& operator=(const Png&) = delete;
};
std::runtime_error failure(const Png& png) {
    return std::runtime_error(std::string("PNG: ") + png.image.message);
}
}
static_assert(sizeof(Pixel)==4);
Image loadPng(const std::filesystem::path& path,int maxDimension) {
    if(maxDimension<1||maxDimension>8192)throw std::invalid_argument("invalid PNG dimension limit");
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
    if(!stream) throw std::runtime_error("cannot open PNG");
    auto size=stream.tellg();
    if(size<=0 || size>128*1024*1024) throw std::runtime_error("invalid PNG file size");
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    stream.seekg(0);
    if(!stream.read(reinterpret_cast<char*>(bytes.data()),size))
        throw std::runtime_error("cannot read PNG");
    return decodePng(bytes,maxDimension);
}
Image decodePng(std::span<const std::uint8_t> bytes,int maxDimension,std::size_t maxPixels){
    if(maxDimension<1||maxDimension>8192||!maxPixels||bytes.empty()||bytes.size()>128*1024*1024)
        throw std::invalid_argument("invalid PNG input limits");
    Png png;
    if(!png_image_begin_read_from_memory(&png.image,bytes.data(),bytes.size()))throw failure(png);
    if(png.image.width>static_cast<unsigned>(maxDimension)||png.image.height>static_cast<unsigned>(maxDimension)||
       !png.image.width||!png.image.height||static_cast<std::uint64_t>(png.image.width)*png.image.height>maxPixels)
        throw std::runtime_error("PNG dimensions exceed engine limits");
    Image image(static_cast<int>(png.image.width),static_cast<int>(png.image.height));
    png.image.format=PNG_FORMAT_RGBA;
    if(!png_image_finish_read(&png.image,nullptr,image.data(),0,nullptr))throw failure(png);
    return image;
}
Brush loadImageBrush(const std::filesystem::path& path,ImageBrushMode mode,Pixel color){
    return makeImageBrush(loadPng(path,BrushImage::maxDimension),mode,color);
}
std::vector<std::uint8_t> encodePng(const Image& image){
    Png png;
    png.image.width=image.width();
    png.image.height=image.height();
    png.image.format=PNG_FORMAT_RGBA;
    png_alloc_size_t size=0;
    if(!png_image_write_to_memory(&png.image,nullptr,&size,0,image.data(),0,nullptr)) throw failure(png);
    std::vector<std::uint8_t> bytes(size);
    if(!png_image_write_to_memory(&png.image,bytes.data(),&size,0,image.data(),0,nullptr)) throw failure(png);
    bytes.resize(size);return bytes;
}
void savePng(const std::filesystem::path& path,const Image& image){
    auto bytes=encodePng(image);
    std::ofstream stream(path,std::ios::binary|std::ios::trunc);
    if(!stream || !stream.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))
        throw std::runtime_error("cannot write PNG");
    stream.close();
    if(!stream) throw std::runtime_error("cannot close PNG");
}
}
