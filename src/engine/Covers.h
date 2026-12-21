#pragma once

// The cover of a look, from its own model: the texture the model wears (its diffuse map) and the part of
// that texture the front cover shows. A book's texture holds the front, the back, the spine and the
// page edges side by side, so the crop is found from the model: the outer faces on the side of the
// book with the most surface (the covers), the front one, and the area of the texture they use (UV).
// UI thread (the model is loaded on demand). Results are kept.
namespace engine::Covers
{
    struct Cover
    {
        bool        ok{ false };
        std::string src;   // img://textures\...dds
        float       u0{ 0 }, v0{ 0 }, u1{ 1 }, v1{ 1 };  // the cover's part of the texture (0..1)
        std::string why;   // when !ok: what went wrong (shown in the log)
        std::string loadedName;  // the loaded texture's own name (the image loader's key for a DDS)
        std::string shown;       // the img:// the loader knows it by ("": not found; the tile shows the name)
        bool        resolved{ false };
    };

    [[nodiscard]] const Cover& Get(int a_look);
}
