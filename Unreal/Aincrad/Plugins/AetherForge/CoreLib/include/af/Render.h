#pragma once
#include "GeoSynth.h"
#include "TextureRecipe.h"
#include <string>
namespace af {

bool writeBytes(const std::string& file,std::span<const uint8_t>);
bool writeOBJ(const std::string& file,const MeshBuffer& mesh);
bool writeTextures(const std::string& root,const Texture& maps);
bool learnPPM(TextureRecipe&,const std::string& file);
bool renderPlate(const std::string& root,const MeshBuffer&,bool hair);
bool renderViews(const std::string& root,const MeshBuffer& mesh,int size);
std::vector<uint8_t> renderPNG(const MeshBuffer& mesh,int size,float degrees,bool wire,bool clay=false);
std::vector<uint8_t> makePNG(const uint8_t* rgb,int width,int height,int channels);
}
