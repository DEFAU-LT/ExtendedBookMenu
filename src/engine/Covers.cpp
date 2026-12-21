#include "engine/Covers.h"

// <windows.h> turns LoadImage into LoadImageW; the image loader's LoadImage is meant here.
#ifdef LoadImage
#    undef LoadImage
#endif

#include "Settings.h"
#include "engine/Catalog.h"
#include "engine/Files.h"

namespace engine::Covers
{
    namespace
    {
        // --- the model's vertices (the vertex layout reading follows Dynamic Book Framework's BookScene)
        float HalfToFloat(std::uint16_t a_h)
        {
            const std::uint32_t sign = (a_h & 0x8000u) << 16;
            std::uint32_t       exp = (a_h >> 10) & 0x1F;
            std::uint32_t       mant = a_h & 0x3FF;
            std::uint32_t       bits;
            if (exp == 0) {
                if (mant == 0) {
                    bits = sign;
                } else {
                    exp = 127 - 15 + 1;
                    while ((mant & 0x400) == 0) {
                        mant <<= 1;
                        --exp;
                    }
                    mant &= 0x3FF;
                    bits = sign | (exp << 23) | (mant << 13);
                }
            } else if (exp == 31) {
                bits = sign | 0x7F800000u | (mant << 13);
            } else {
                bits = sign | ((exp + 127 - 15) << 23) | (mant << 13);
            }
            float f;
            std::memcpy(&f, &bits, sizeof(f));
            return f;
        }

        struct Layout
        {
            std::uint32_t stride{ 0 }, pos{ 0 }, uv{ 0 };
            bool          hasUV{ false }, fullPrecision{ false };
        };

        Layout ReadLayout(const RE::BSGraphics::VertexDesc& a_desc)
        {
            std::uint64_t d = 0;
            std::memcpy(&d, &a_desc, sizeof(d));
            const std::uint64_t flags = d >> 44;
            Layout              l;
            l.stride = static_cast<std::uint32_t>(d & 0xF) * 4;
            l.pos = static_cast<std::uint32_t>((d >> 4) & 0xF) * 4;
            l.uv = static_cast<std::uint32_t>((d >> 8) & 0xF) * 4;
            l.hasUV = (flags & 0x2) != 0;
            l.fullPrecision = (flags & 0x400) != 0;
            if (l.hasUV && l.uv > l.pos) {
                l.fullPrecision = (l.uv - l.pos) >= 16;  // 16 bytes of position: floats; 8: halves
            }
            return l;
        }

        RE::NiPoint3 ReadPosition(const std::uint8_t* a_v, const Layout& a_l)
        {
            float p[3];
            if (a_l.fullPrecision) {
                std::memcpy(p, a_v + a_l.pos, sizeof(p));
            } else {
                std::uint16_t h[3];
                std::memcpy(h, a_v + a_l.pos, sizeof(h));
                for (int k = 0; k < 3; ++k) {
                    p[k] = HalfToFloat(h[k]);
                }
            }
            return { p[0], p[1], p[2] };
        }

        std::pair<float, float> ReadUV(const std::uint8_t* a_v, const Layout& a_l)
        {
            std::uint16_t t[2];
            std::memcpy(t, a_v + a_l.uv, sizeof(t));
            return { HalfToFloat(t[0]), HalfToFloat(t[1]) };
        }

        struct Vertex
        {
            RE::NiPoint3 p;  // in the model's space
            float        u{ 0 }, v{ 0 };
        };

        struct Shape
        {
            RE::BSGeometry*            geo{ nullptr };
            std::vector<Vertex>        verts;
            std::vector<std::uint16_t> tris;
            std::string                texture;
            std::string                loadedName;  // the loaded texture's own name (the game's key for it)
        };

        RE::BSLightingShaderMaterialBase* Material(RE::BSGeometry* a_geo)
        {
            auto* shader = a_geo->GetGeometryRuntimeData().shaderProperty.get();
            auto* base = shader ? shader->GetBaseMaterial() : nullptr;
            if (!base || base->GetType() != RE::BSShaderMaterial::Type::kLighting) {
                return nullptr;
            }
            return static_cast<RE::BSLightingShaderMaterialBase*>(base);
        }

        std::string DiffusePath(RE::BSGeometry* a_geo)
        {
            auto*       material = Material(a_geo);
            auto*       set = material ? material->textureSet.get() : nullptr;
            const char* path = set ? set->GetTexturePath(RE::BSTextureSet::Texture::kDiffuse) : nullptr;
            return path ? path : "";
        }

        std::string LoadedName(RE::BSGeometry* a_geo)
        {
            auto*       material = Material(a_geo);
            auto*       texture = material ? material->diffuseTexture.get() : nullptr;
            const char* name = texture ? texture->name.c_str() : nullptr;
            return name ? name : "";
        }

        // a shape's triangles and vertices in the model's space (a_toModel: its place in the model)
        bool ReadShape(RE::BSGeometry* a_geo, const RE::NiTransform& a_toModel, Shape& a_out, std::string& a_info)
        {
            auto&                data = a_geo->GetGeometryRuntimeData();
            const std::uint8_t*  raw = nullptr;
            std::uint32_t        count = 0;
            Layout               layout = ReadLayout(data.vertexDesc);
            auto*                skin = data.skinInstance.get();
            if (skin && skin->skinPartition && skin->skinPartition->numPartitions > 0) {
                // skinned: the bind pose (the cover's shape on the texture does not depend on the pose)
                auto& part = skin->skinPartition->partitions[0];
                raw = part.buffData ? part.buffData->rawVertexData : nullptr;
                count = skin->skinPartition->vertexCount;
                layout = ReadLayout(part.vertexDesc);
                if (part.triList) {
                    a_out.tris.assign(part.triList, part.triList + static_cast<std::size_t>(part.triangles) * 3);
                }
                a_info += std::format(" '{}' skinned {} vertices", a_geo->name.c_str(), count);
            } else if (auto* tri = a_geo->AsTriShape(); tri && data.rendererData) {
                raw = data.rendererData->rawVertexData;
                count = tri->GetTrishapeRuntimeData().vertexCount;
                if (data.rendererData->rawIndexData) {
                    const auto* idx = data.rendererData->rawIndexData;
                    a_out.tris.assign(idx, idx + static_cast<std::size_t>(tri->GetTrishapeRuntimeData().triangleCount) * 3);
                }
                a_info += std::format(" '{}' {} vertices", a_geo->name.c_str(), count);
            } else {
                a_info += std::format(" '{}' (no shape data)", a_geo->name.c_str());
            }
            if (!raw || count == 0 || layout.stride == 0 || !layout.hasUV || a_out.tris.size() < 3) {
                a_info += std::format(" [unreadable: raw {} uv {} stride {} triangles {}]", raw != nullptr, layout.hasUV, layout.stride, a_out.tris.size() / 3);
                return false;
            }
            a_out.geo = a_geo;
            a_out.verts.reserve(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                const auto* v = raw + static_cast<std::size_t>(i) * layout.stride;
                Vertex      vert;
                vert.p = a_toModel * ReadPosition(v, layout);
                std::tie(vert.u, vert.v) = ReadUV(v, layout);
                a_out.verts.push_back(vert);
            }
            a_out.texture = DiffusePath(a_geo);
            a_out.loadedName = LoadedName(a_geo);
            if (a_out.loadedName.empty()) {
                a_out.loadedName = a_out.texture;  // not loaded yet: the model's own spelling
            }
            return true;
        }

        template <class F>
        void WalkShapes(RE::NiAVObject* a_object, const RE::NiTransform& a_parent, F&& a_each, int a_depth = 0)
        {
            if (!a_object || a_depth > 16) {
                return;
            }
            const RE::NiTransform here = a_depth == 0 ? RE::NiTransform{} : a_parent * a_object->local;  // the root's own place is ignored
            if (auto* geo = a_object->AsGeometry()) {
                a_each(geo, here);
            }
            if (auto* node = a_object->AsNode()) {
                for (auto& child : node->GetChildren()) {
                    WalkShapes(child.get(), here, a_each, a_depth + 1);
                }
            }
        }

        RE::NiPoint3 Cross(const RE::NiPoint3& a, const RE::NiPoint3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
        RE::NiPoint3 Sub(const RE::NiPoint3& a, const RE::NiPoint3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
        float        Get(const RE::NiPoint3& a, int i) { return i == 0 ? a.x : i == 1 ? a.y : a.z; }

        std::string TextureSrc(std::string a_path)
        {
            std::ranges::replace(a_path, '/', '\\');
            std::ranges::transform(a_path, a_path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (a_path.starts_with("data\\")) {
                a_path.erase(0, 5);
            }
            if (!a_path.starts_with("textures\\")) {
                a_path = "textures\\" + a_path;
            }
            return "img://" + a_path;
        }

        Cover Find(int a_look)
        {
            Cover       c;
            const auto& looks = Catalog::Looks();
            if (a_look < 0 || a_look >= static_cast<int>(looks.size())) {
                c.why = "no such look";
                return c;
            }
            const auto&                       model = looks[a_look].model;  // the world model, with its swaps (a note's paper style)
            RE::NiPointer<RE::NiNode>         loaded;
            RE::BSModelDB::DBTraits::ArgsType args;
            if (RE::BSModelDB::Demand(model.c_str(), loaded, args) != RE::BSResource::ErrorCode::kNone || !loaded) {
                c.why = "model not loaded";
                return c;
            }
            std::vector<Shape> shapes;
            std::string        info;
            WalkShapes(loaded.get(), RE::NiTransform{}, [&](RE::BSGeometry* a_geo, const RE::NiTransform& a_toModel) {
                Shape s;
                if (ReadShape(a_geo, a_toModel, s, info)) {
                    // the look's texture swap for this shape (a cover mod's own cover)
                    if (auto* swap = a_geo->name.c_str() ? Catalog::SwapFor(a_look, a_geo->name.c_str()) : nullptr) {
                        const char* path = swap->GetTexturePath(RE::BSTextureSet::Texture::kDiffuse);
                        if (path && *path) {
                            s.texture = path;
                            s.loadedName = path;  // its own spelling: the game's key if it is loaded already
                            info += " (swapped)";
                        }
                    }
                    if (!s.texture.empty()) {
                        shapes.push_back(std::move(s));
                    }
                }
            });
            if (shapes.empty()) {
                c.why = "no readable shape with a texture:" + info;
                return c;
            }

            // the triangles' facing: area per side (+x, -x, +y, -y, +z, -z)
            struct Tri
            {
                int   shape, a, b, c, side;
                float area, depth;  // depth: how far out along its side (the outer faces are the cover)
            };
            std::vector<Tri> tris;
            float            sideArea[6]{};
            for (int si = 0; si < static_cast<int>(shapes.size()); ++si) {
                const auto& s = shapes[si];
                for (std::size_t t = 0; t + 2 < s.tris.size(); t += 3) {
                    const int a = s.tris[t], b = s.tris[t + 1], cc = s.tris[t + 2];
                    if (a >= static_cast<int>(s.verts.size()) || b >= static_cast<int>(s.verts.size()) || cc >= static_cast<int>(s.verts.size())) {
                        continue;
                    }
                    const auto  n = Cross(Sub(s.verts[b].p, s.verts[a].p), Sub(s.verts[cc].p, s.verts[a].p));
                    const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                    if (len < 1e-8f) {
                        continue;
                    }
                    int axis = 0;
                    for (int k = 1; k < 3; ++k) {
                        if (std::abs(Get(n, k)) > std::abs(Get(n, axis))) {
                            axis = k;
                        }
                    }
                    if (std::abs(Get(n, axis)) / len < 0.8f) {
                        continue;  // a slanted face (edges, rounded spine)
                    }
                    const bool positive = Get(n, axis) > 0;
                    const int  side = axis * 2 + (positive ? 0 : 1);
                    const float depth = (Get(s.verts[a].p, axis) + Get(s.verts[b].p, axis) + Get(s.verts[cc].p, axis)) / 3.0f * (positive ? 1.0f : -1.0f);
                    tris.push_back({ si, a, b, cc, side, len * 0.5f, depth });
                    sideArea[side] += len * 0.5f;
                }
            }
            // the axis with the most surface is the one the covers face; the front: + on that axis
            // (books lie cover up), unless the ini says otherwise
            int axis = 0;
            for (int k = 1; k < 3; ++k) {
                if (sideArea[k * 2] + sideArea[k * 2 + 1] > sideArea[axis * 2] + sideArea[axis * 2 + 1]) {
                    axis = k;
                }
            }
            const int side = axis * 2 + (Settings::Get().coverBack ? 1 : 0);
            // the outer layer of that side only (not the inside of the cover, not the page block)
            float outer = -1e30f;
            for (const auto& t : tris) {
                if (t.side == side) {
                    outer = std::max(outer, t.depth);
                }
            }
            // the shape holding most of that layer gives the texture; its triangles give the crop
            std::vector<float> shapeArea(shapes.size(), 0.0f);
            float              tolerance = 0.0f;
            {
                float lo = 1e30f;
                for (const auto& t : tris) {
                    if (t.side == side) {
                        lo = std::min(lo, t.depth);
                    }
                }
                tolerance = std::max(0.05f, (outer - lo) * 0.25f);
            }
            for (const auto& t : tris) {
                if (t.side == side && t.depth >= outer - tolerance) {
                    shapeArea[t.shape] += t.area;
                }
            }
            const int best = static_cast<int>(std::ranges::max_element(shapeArea) - shapeArea.begin());
            if (shapeArea[best] <= 0.0f) {
                c.why = "no cover faces found";
                return c;
            }
            // The cover's faces, grouped into pieces of the texture (triangles sharing vertices). A strap or
            // clasp lying over the front (a journal's) is cut from elsewhere on the texture - often the
            // back: the crop is the biggest piece, with the pieces next to it on the texture.
            const auto& s = shapes[best];
            std::vector<const Tri*> front;
            for (const auto& t : tris) {
                if (t.shape == best && t.side == side && t.depth >= outer - tolerance) {
                    front.push_back(&t);
                }
            }
            std::vector<int> parent(s.verts.size());
            for (std::size_t i = 0; i < parent.size(); ++i) {
                parent[i] = static_cast<int>(i);
            }
            std::function<int(int)> root = [&](int a_i) { return parent[a_i] == a_i ? a_i : parent[a_i] = root(parent[a_i]); };
            for (const auto* t : front) {
                parent[root(t->b)] = root(t->a);
                parent[root(t->c)] = root(t->a);
            }
            struct Piece
            {
                float area{ 0 }, u0{ 1e30f }, v0{ 1e30f }, u1{ -1e30f }, v1{ -1e30f };
                bool  taken{ false };
            };
            std::map<int, Piece> pieces;
            for (const auto* t : front) {
                auto& p = pieces[root(t->a)];
                p.area += t->area;
                for (const int i : { t->a, t->b, t->c }) {
                    p.u0 = std::min(p.u0, s.verts[i].u);
                    p.u1 = std::max(p.u1, s.verts[i].u);
                    p.v0 = std::min(p.v0, s.verts[i].v);
                    p.v1 = std::max(p.v1, s.verts[i].v);
                }
            }
            Piece* biggest = nullptr;
            for (auto& [key, p] : pieces) {
                if (!biggest || p.area > biggest->area) {
                    biggest = &p;
                }
            }
            float u0 = biggest->u0, v0 = biggest->v0, u1 = biggest->u1, v1 = biggest->v1;
            biggest->taken = true;
            for (bool grew = true; grew;) {
                grew = false;
                constexpr float kGap = 0.02f;  // pieces touching the crop on the texture belong to it
                for (auto& [key, p] : pieces) {
                    if (!p.taken && p.u0 <= u1 + kGap && p.u1 >= u0 - kGap && p.v0 <= v1 + kGap && p.v1 >= v0 - kGap) {
                        p.taken = true;
                        grew = true;
                        u0 = std::min(u0, p.u0);
                        u1 = std::max(u1, p.u1);
                        v0 = std::min(v0, p.v0);
                        v1 = std::max(v1, p.v1);
                    }
                }
            }
            if (pieces.size() > 1) {
                info += std::format(" [{} pieces on the cover side]", pieces.size());
            }
            // a texture repeats outside 0..1: moved back into the first copy
            const float du = std::floor(u0), dv = std::floor(v0);
            c.u0 = std::clamp(u0 - du, 0.0f, 1.0f);
            c.u1 = std::clamp(u1 - du, 0.0f, 1.0f);
            c.v0 = std::clamp(v0 - dv, 0.0f, 1.0f);
            c.v1 = std::clamp(v1 - dv, 0.0f, 1.0f);
            if (c.u1 - c.u0 < 0.02f || c.v1 - c.v0 < 0.02f) {
                c.u0 = c.v0 = 0.0f;  // too thin to be a cover: the whole texture
                c.u1 = c.v1 = 1.0f;
            }
            c.src = TextureSrc(s.texture);
            c.loadedName = s.loadedName;
            c.ok = true;
            static const char* kSides[] = { "+x", "-x", "+y", "-y", "+z", "-z" };
            logger::info("Cover {}: {} [{}] from '{}' side {} ({:.0f} / {:.0f} / {:.0f} area on x / y / z): uv {:.2f},{:.2f} - {:.2f},{:.2f}{}", a_look,
                looks[a_look].name, c.src, s.geo->name.c_str(), kSides[side], sideArea[0] + sideArea[1], sideArea[2] + sideArea[3], sideArea[4] + sideArea[5],
                c.u0, c.v0, c.u1, c.v1, Settings::Get().debug ? " | loaded as '" + s.loadedName + "' |" + info : std::string());
            return c;
        }

        std::unordered_map<int, Cover> g_covers;

        bool Registered(const std::string& a_src)
        {
            auto* manager = RE::BSScaleformManager::GetSingleton();
            auto* loader = manager ? manager->imageLoader.get() : nullptr;
            if (auto* found = loader ? loader->LoadImage(a_src.c_str()) : nullptr) {
                found->Release();
                return true;
            }
            return false;
        }

        // The game registers a DDS under its loaded texture's own name (a PNG under its path), and finds
        // img://x by x exactly (case too). The texture is already loaded for the model, so its name is
        // whatever the model asked for: the right spelling is tried until the loader knows it.
        void Resolve(Cover& a_cover)
        {
            Files::Preload(a_cover.src);  // registers it (for as long as the book is open)
            std::vector<std::string> tries{ a_cover.src };
            auto                     add = [&](std::string a_name) {
                if (a_name.empty()) {
                    return;
                }
                std::string withSlashes = a_name;
                std::ranges::replace(withSlashes, '/', '\\');
                for (const auto& name : { a_name, withSlashes }) {
                    for (const auto& prefix : { std::string(), std::string("textures\\"), std::string("data\\textures\\") }) {
                        const auto src = "img://" + (name.starts_with("textures") || name.starts_with("Textures") || name.starts_with("data") ||
                                                                name.starts_with("Data") ?
                                                            name :
                                                            prefix + name);
                        if (std::ranges::find(tries, src) == tries.end()) {
                            tries.push_back(src);
                        }
                    }
                }
            };
            add(a_cover.loadedName);
            add(a_cover.src.substr(6));
            for (std::size_t i = 0; i < tries.size(); ++i) {
                const auto& src = tries[i];
                if (i > 0 && !Registered(src)) {
                    Files::Preload(src);  // registered under this spelling
                }
                if (Registered(src)) {
                    if (src != a_cover.src || !a_cover.resolved) {
                        logger::info("Cover: '{}' is known to the image loader as '{}'", a_cover.src, src);
                    }
                    a_cover.shown = src;
                    a_cover.resolved = true;
                    return;
                }
            }
            std::string tried;
            for (const auto& src : tries) {
                tried += (tried.empty() ? "" : ", ") + src;
            }
            logger::warn("Cover: the image loader knows none of {} (the tile shows the name)", tried);
            a_cover.shown.clear();
        }
    }

    const Cover& Get(int a_look)
    {
        auto it = g_covers.find(a_look);
        if (it == g_covers.end()) {
            Cover c = Find(a_look);
            if (!c.ok) {
                logger::info("Cover {}: none ({})", a_look, c.why);
            }
            it = g_covers.emplace(a_look, std::move(c)).first;
        }
        if (it->second.ok) {
            Resolve(it->second);  // registered again every time: the loader forgets it when the book closes
        }
        return it->second;
    }
}
