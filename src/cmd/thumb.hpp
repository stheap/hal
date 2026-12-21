#pragma once
#include "common.hpp"

namespace hal {

/// How to make the thumbnail: the `thumb.*` keys of `hal config`.
struct ThumbSettings {
    std::string image;                // the file to use
    std::string fit = "contain";      // contain | cover | stretch
    std::string bg = "black";         // padding for contain: a colour, "blur" or "none"
    std::string gravity = "center";   // the part cover keeps
    std::string crop;                 // ImageMagick geometry, applied first (WxH+X+Y)
    std::string out;                  // also keep the processed image here
    std::string card;                 // another card than the first one
    int w = 720, h = 1008;            // output size, a 5:7 card
    bool raw = false;                 // upload the file as it is
    bool dry = false;                 // only make the image
};

/// "" if the settings are usable, else what is wrong. Local only.
std::string checkThumb(const ThumbSettings& o);
/// Sets `o.w` and `o.h` from "WxH"; false if it isn't one.
bool parseThumbSize(const std::string& s, ThumbSettings& o);
/// Makes the image and sets it as the deck's thumbnail. Returns 0 on success.
int setThumbnail(const std::string& deckId, const ThumbSettings& o);
/// "720x1008 (file 123)" for a deck reply that carries initialCard.backgroundImage, "" if it has none.
std::string thumbnailInfo(const json& deck);

}  // namespace hal
