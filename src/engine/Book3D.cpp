#include "engine/Book3D.h"

#include "Settings.h"
#include "engine/Catalog.h"
#include "engine/Dbf.h"

#include <deque>
#include <set>
#include <sstream>

// How the game moves the book (SkyrimSE.exe AE 1.7.104, BookMenu::ProcessMessage, Address Library
// 51049):
// - the book model (bookModel) is drawn by the menu; it opens and closes with the animation events
//   "Open" / "Close" sent to the menu's own animation graph (BookMenu is a
//   SimpleAnimationGraphManagerHolder; "PageForward" / "PageBack" turn pages). The graph's event sink
//   (51059) only plays sounds, so sending "Close" closes the book and the menu stays open.
// - while the book flies in (opening) and out (closing the menu) the game writes the model's local
//   rotate / translate / scale every frame; otherwise it leaves them alone.
// So the pose here is "what the game set" (re-read whenever it changed it) plus ours: smaller and
// lower (fBookScale / fBookOffset), the drag turn, and the slide of the New book tab.
// Looks (other books' models) are attached as children of the book model: the menu only draws that
// model, so a node beside it is never seen. The book's own parts are hidden meanwhile.

namespace engine::Book3D
{
    namespace
    {
        constexpr float kPi = std::numbers::pi_v<float>;
        float           Rad(float a_degrees) { return a_degrees * kPi / 180.0f; }

        RE::NiMatrix3 AxisRotation(int a_axis, float a_radians)
        {
            const float   c = std::cos(a_radians), s = std::sin(a_radians);
            RE::NiMatrix3 m;
            m.entry[0][0] = m.entry[1][1] = m.entry[2][2] = 1.0f;
            const int i = (a_axis + 1) % 3, j = (a_axis + 2) % 3;
            m.entry[i][i] = c;
            m.entry[i][j] = -s;
            m.entry[j][i] = s;
            m.entry[j][j] = c;
            return m;
        }

        float& Component(RE::NiPoint3& a_p, int a_axis) { return a_axis == 0 ? a_p.x : a_axis == 1 ? a_p.y : a_p.z; }

        bool Same(const RE::NiTransform& a, const RE::NiTransform& b)
        {
            constexpr float e = 1e-4f;
            if (std::abs(a.scale - b.scale) > e || std::abs(a.translate.x - b.translate.x) > e || std::abs(a.translate.y - b.translate.y) > e ||
                std::abs(a.translate.z - b.translate.z) > e) {
                return false;
            }
            for (int r = 0; r < 3; ++r) {
                for (int c = 0; c < 3; ++c) {
                    if (std::abs(a.rotate.entry[r][c] - b.rotate.entry[r][c]) > e) {
                        return false;
                    }
                }
            }
            return true;
        }

        RE::GPtr<RE::BookMenu> Menu()
        {
            auto* ui = RE::UI::GetSingleton();
            return ui ? ui->GetMenu<RE::BookMenu>() : RE::GPtr<RE::BookMenu>{};
        }

        RE::NiAVObject* BookModel()
        {
            const auto menu = Menu();
            return menu ? menu->GetRuntimeData().bookModel.get() : nullptr;
        }

        // A note's model (Clutter/Books/Note01.nif and its kind) lies folded; the game unfolds it with its
        // animation. Its open pose, by node name (the same pose Side Notes uses; the framework's recorded
        // pose file replaces it when there is one): animations removed, the pose set.
        namespace Notes
        {
            struct Bone
            {
                RE::NiMatrix3 rotate;
                RE::NiPoint3  translate;
                float         scale{ 1.0f };
                bool          hidden{ false };
            };
            std::unordered_map<std::string, Bone> g_pose;
            bool                                  g_loaded{ false };

            constexpr auto kPoseFile = "Data/SKSE/Plugins/DynamicBookFramework_NotePose.txt";
            constexpr auto kDefaultPose =
                "Note Root|0.0006181 -1 -0.000617802 -0.000617802 -0.000618219 1 -1 -0.000617802 -0.000618219 0 0 0 1 0\n"
                "Note Fold1|0.000976741 0 -1 0 1 0 1 0 0.000976741 -0.190515 0.0887959 -0.329859 1 0\n"
                "Note Fold2|1 0 0 0 1 0 0 0 1 0.202992 0 0 1 0\n"
                "PageText|1 0 0 0 1 0 0 0 1 0.271092 -0.774181 2.57405 1 1\n"
                "Note Fold3|1 0 0 0 1 0 0 0 1 0.226734 0 0 1 0\n"
                "Note Fold Nub|0.491661 0 -0.870787 0 1 0 0.870787 0 0.491661 10.8884 2.98656e-25 5.96046e-08 1 0\n"
                "BottomPage:1|1 0 0 0 1 0 0 0 1 0 0 0 1 0\n"
                "PivotAdjust|1 0 0 0 1 0 0 0 1 0 0 0.363641 1 0\n"
                "Base Page1|1 0 0 0 1 0 0 0 1 0 0 0.363641 1 0\n";

            void Read(std::istream& a_in)
            {
                std::string line;
                while (std::getline(a_in, line)) {
                    if (!line.empty() && line.back() == '\r') {
                        line.pop_back();
                    }
                    const auto bar = line.find('|');
                    if (bar == std::string::npos) {
                        continue;
                    }
                    Bone               bone;
                    std::istringstream values(line.substr(bar + 1));
                    for (auto& row : bone.rotate.entry) {
                        for (auto& value : row) {
                            values >> value;
                        }
                    }
                    int hidden = 0;
                    values >> bone.translate.x >> bone.translate.y >> bone.translate.z >> bone.scale >> hidden;
                    bone.hidden = hidden != 0;
                    if (values) {
                        g_pose[line.substr(0, bar)] = bone;
                    }
                }
            }

            void Load()
            {
                if (g_loaded) {
                    return;
                }
                g_loaded = true;
                std::ifstream file(kPoseFile);
                Read(file);
                if (g_pose.empty()) {
                    std::istringstream builtIn(kDefaultPose);
                    Read(builtIn);
                }
                logger::info("Book 3D: a note's open pose: {} parts", g_pose.size());
            }

            void Unfold(RE::NiNode* a_note);
        }

        template <class F>
        void Walk(RE::NiAVObject* a_object, F&& a_each, int a_depth = 0)
        {
            if (!a_object || a_depth > 16) {
                return;
            }
            a_each(a_object);
            if (auto* node = a_object->AsNode()) {
                for (auto& child : node->GetChildren()) {
                    Walk(child.get(), a_each, a_depth + 1);
                }
            }
        }

        void Notes::Unfold(RE::NiNode* a_note)
        {
            Notes::Load();
            int removed = 0, posed = 0;
            Walk(a_note, [&](RE::NiAVObject* a_part) {
                for (int guard = 0; guard < 16; ++guard) {
                    auto* controller = a_part->GetControllers();
                    if (!controller) {
                        break;
                    }
                    a_part->RemoveController(controller);
                    ++removed;
                }
                if (a_part == a_note || !a_part->name.c_str()) {
                    return;
                }
                if (const auto it = Notes::g_pose.find(a_part->name.c_str()); it != Notes::g_pose.end()) {
                    a_part->local.rotate = it->second.rotate;
                    a_part->local.translate = it->second.translate;
                    a_part->local.scale = it->second.scale;
                    a_part->SetAppCulled(it->second.hidden);
                    ++posed;
                }
            });
            logger::info("Book 3D: note unfolded: {} animation(s) removed, {} part(s) posed{}", removed, posed,
                posed == 0 ? " (its parts are not named as the vanilla note's: it stays as modelled)" : "");
        }

        void UpdateNode(RE::NiAVObject* a_node)
        {
            RE::NiUpdateData data;
            a_node->Update(data);
        }

        // "Open" / "Close" to the menu's animation graph (what the game itself sends)
        bool SendBookEvent(const char* a_event)
        {
            const auto menu = Menu();
            if (!menu) {
                logger::info("Book 3D: '{}': no Book Menu", a_event);
                return false;
            }
            if (REL::Module::IsVR()) {
                logger::info("Book 3D: '{}': not on Skyrim VR", a_event);
                return false;
            }
            // Before "Close", what the game does when it closes a book (BookMenu, hide): the page movie's
            // PrepForClose. The framework keeps 4 page images and a window over them; after page turns the
            // spread shown can sit in images 3-4, but the closing (and the opening) animation draws the
            // spread from images 1-2: without this the book showed one sheet back while it closed, and after
            // it opened again, until the next page turn.
            if (std::string_view(a_event) == "Close") {
                if (auto* movie = menu->GetRuntimeData().book.get()) {
                    RE::GFxValue ignored;
                    const bool   prepared = movie->Invoke("BookMenu.BookMenuInstance.PrepForClose", &ignored, nullptr, 0);
                    logger::info("Book 3D: pages prepared for closing: {}", prepared);
                }
            }
            // BookMenu's SimpleAnimationGraphManagerHolder base is at +0x30 (SE / AE). CommonLib leaves
            // that base out when it is built for VR too, so it is reached by its offset.
            auto* holder = reinterpret_cast<RE::SimpleAnimationGraphManagerHolder*>(reinterpret_cast<std::uintptr_t>(menu.get()) + 0x30);
            const bool ok = holder->NotifyAnimationGraph(RE::BSFixedString(a_event));
            logger::info("Book 3D: animation event '{}' sent to the book: {}", a_event, ok ? "accepted" : "refused by its graph");
            return ok;
        }

        enum class Phase
        {
            kNone,     // the book (open, or closed with the close key)
            kClosing,  // New book: the book closes where it is
            kClosed,   // New book: the book, closed
            kOut,      // the shown thing (book or look) slides away
            kIn,       // the next thing slides in
            kShown,    // a look in place
            kOpening,  // back from New book: the book opens again
        };

        struct State
        {
            RE::NiAVObject* book{ nullptr };
            RE::NiTransform base;     // what the game set
            RE::NiTransform written;  // what we set last (scale 0 until then: never equal)
            bool            haveBase{ false };
            int             rebases{ 0 };
            bool            loggedPose{ false };
            bool            closedByKey{ false };
            float           reopening{ 0.0f };  // seconds left of the Open animation (after the close key)

            Phase phase{ Phase::kNone };
            float timer{ 0.0f };
            float slide{ 0.0f };     // along the slide axis, world units
            int   look{ -1 };        // look shown (-1: the book itself)
            int   nextLook{ -1 };    // what comes in after the slide out (-1: the book)
            int   direction{ 1 };
            bool  leaving{ false };  // the tab was left: open the book once it is back

            RE::NiPointer<RE::NiNode>    lookNode;
            std::vector<RE::NiAVObject*> hiddenParts;  // the book's own children we hid
            std::deque<std::pair<int, int>> queued;     // looks asked for while one was sliding (look, direction)
        };

        std::mutex        g_lock;
        State             g_state;
        std::atomic<bool> g_rotating{ false };
        std::atomic<bool> g_moving{ false };  // Ctrl + right drag: the book is moved (fBookOffset)
        std::atomic<bool> g_moved{ false };   // let go after a move: the ini is written (UI thread)
        std::mutex        g_moveLock;
        float             g_moveX{ 0 }, g_moveY{ 0 };  // mouse pixels not applied yet

        // the book's opacity (below 1 the world shows through): eased to what is asked
        std::atomic<bool> g_seeThrough{ false };
        float             g_alpha{ 1.0f };
        bool              g_alphaSet{ false };  // the model holds a value of ours (put back to 1 when done)
        bool              g_alphaLogged{ false };

        // the turn: yaw around the vertical axis through the book (the spine), pitch around the
        // horizontal axis across the screen; no limit; it keeps its speed when let go and slows down
        struct Turn
        {
            float yaw{ 0.0f }, pitch{ 0.0f };          // degrees (main thread)
            float yawSpeed{ 0.0f }, pitchSpeed{ 0.0f };  // degrees per second
            float pendingX{ 0.0f }, pendingY{ 0.0f };    // mouse pixels from the input thread
            bool  resetting{ false };
        };
        std::mutex g_turnLock;
        Turn       g_turn;

        float Wrap(float a_degrees)
        {
            a_degrees = std::fmod(a_degrees, 360.0f);
            if (a_degrees > 180.0f) {
                a_degrees -= 360.0f;
            } else if (a_degrees < -180.0f) {
                a_degrees += 360.0f;
            }
            return a_degrees;
        }

        // one frame of the turn (call with g_lock); returns the angles to show
        std::pair<float, float> StepTurn(float a_seconds)
        {
            std::scoped_lock lock(g_turnLock);
            auto&            t = g_turn;
            const auto&      settings = Settings::Get();
            const float      dt = std::clamp(a_seconds, 0.0001f, 0.1f);
            if (g_rotating) {
                const float dy = t.pendingX * settings.rotateSpeed, dp = t.pendingY * settings.rotateSpeed;
                t.yaw = Wrap(t.yaw + dy);
                t.pitch = Wrap(t.pitch + dp);
                // the speed of the drag, smoothed over a few frames (kept when the button is let go)
                const float k = std::min(1.0f, dt * 18.0f);
                t.yawSpeed += (dy / dt - t.yawSpeed) * k;
                t.pitchSpeed += (dp / dt - t.pitchSpeed) * k;
            } else if (t.resetting) {
                // eases back to the front: fast first, slow at the end
                const float k = 1.0f - std::exp(-dt * settings.resetEase);
                t.yaw = Wrap(t.yaw + (0.0f - Wrap(t.yaw)) * k);
                t.pitch = Wrap(t.pitch + (0.0f - Wrap(t.pitch)) * k);
                if (std::abs(t.yaw) < 0.05f && std::abs(t.pitch) < 0.05f) {
                    t.yaw = t.pitch = 0.0f;
                    t.resetting = false;
                }
            } else if (t.yawSpeed != 0.0f || t.pitchSpeed != 0.0f) {
                // let go: it carries on and slows down
                t.yaw = Wrap(t.yaw + t.yawSpeed * dt);
                t.pitch = Wrap(t.pitch + t.pitchSpeed * dt);
                const float keep = std::exp(-dt * settings.rotateFriction);
                t.yawSpeed *= keep;
                t.pitchSpeed *= keep;
                if (std::abs(t.yawSpeed) < 0.5f && std::abs(t.pitchSpeed) < 0.5f) {
                    t.yawSpeed = t.pitchSpeed = 0.0f;
                }
            }
            t.pendingX = t.pendingY = 0.0f;
            return { t.yaw, t.pitch };
        }

        void StopTurn(bool a_front)
        {
            std::scoped_lock lock(g_turnLock);
            g_turn.yawSpeed = g_turn.pitchSpeed = 0.0f;
            g_turn.pendingX = g_turn.pendingY = 0.0f;
            g_turn.resetting = false;
            if (a_front) {
                g_turn.yaw = g_turn.pitch = 0.0f;
            }
        }

        std::pair<float, float> g_shownTurn{ 0.0f, 0.0f };  // this frame's angles (g_lock)

        bool Debug() { return Settings::Get().debug; }

        void ShowOwnParts(bool a_show)
        {
            auto& s = g_state;
            auto* node = s.book ? s.book->AsNode() : nullptr;
            if (!node) {
                return;
            }
            if (!a_show) {
                if (!s.hiddenParts.empty()) {
                    return;
                }
                for (auto& child : node->GetChildren()) {
                    auto* part = child.get();
                    if (!part || part == s.lookNode.get() || part->GetFlags().any(RE::NiAVObject::Flag::kHidden)) {
                        continue;
                    }
                    part->GetFlags().set(RE::NiAVObject::Flag::kHidden);
                    s.hiddenParts.push_back(part);
                }
                if (Debug()) {
                    logger::info("Book 3D: the book's {} parts hidden", s.hiddenParts.size());
                }
            } else {
                // only parts still on the book (pointers compared, never followed)
                for (auto& child : node->GetChildren()) {
                    auto* part = child.get();
                    if (part && std::find(s.hiddenParts.begin(), s.hiddenParts.end(), part) != s.hiddenParts.end()) {
                        part->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
                    }
                }
                s.hiddenParts.clear();
            }
        }

        void DetachLook()
        {
            auto& s = g_state;
            if (s.lookNode) {
                if (auto* node = s.book ? s.book->AsNode() : nullptr) {
                    node->DetachChild(s.lookNode.get());
                }
            }
            s.lookNode.reset();
            s.look = -1;
        }

        // a_look's model as a child of the book model (which carries the pose and the slide)
        bool AttachLook(int a_look)
        {
            auto&       s = g_state;
            const auto& looks = Catalog::Looks();
            DetachLook();
            auto* bookNode = s.book ? s.book->AsNode() : nullptr;
            if (a_look < 0 || a_look >= static_cast<int>(looks.size()) || !bookNode) {
                logger::warn("Book 3D: look {} cannot be shown (catalog {} looks, book model {})", a_look, looks.size(),
                    bookNode ? "is a node" : "missing or not a node");
                return false;
            }
            // a note is read with its book's inventory model (INAM, the one the Book Menu loads: the
            // sheet that opens), not the folded sheet the world shows
            const std::string model = Catalog::ShownModel(a_look);
            if (looks[a_look].note && Debug()) {
                logger::info("Book 3D: look {} is a note: shown with {}", a_look, looks[a_look].reading.empty() ? "its world model (no reading model)" : "its reading model " + model);
            }
            RE::NiPointer<RE::NiNode>         loaded;
            RE::BSModelDB::DBTraits::ArgsType args;
            const auto                        error = RE::BSModelDB::Demand(model.c_str(), loaded, args);
            if (error != RE::BSResource::ErrorCode::kNone || !loaded) {
                logger::warn("Book 3D: model '{}' of look {} not loaded (error {})", model, a_look, static_cast<int>(error));
                return false;
            }
            auto* clone = loaded->Clone();
            auto* node = clone ? clone->AsNode() : nullptr;
            if (!node) {
                logger::warn("Book 3D: model '{}' could not be copied", model);
                return false;
            }
            // The model is kept whole (its skinned shapes point back at its root). A world model fades
            // with distance: its fade nodes are told to ignore fading and always draw, and held at full
            // (KeepVisible) - on the menu nothing fades them in.
            // A world model also carries physics (collision) and animation controllers that place it
            // themselves when it updates: with no physics world on the menu they put it at the scene's
            // origin (the models that never showed). The copy keeps neither.
            int fades = 0, collisions = 0, controllers = 0;
            Walk(node, [&](RE::NiAVObject* a_part) {
                a_part->GetFlags().set(RE::NiAVObject::Flag::kIgnoreFade);
                a_part->GetFlags().set(RE::NiAVObject::Flag::kAlwaysDraw);
                if (auto* fade = a_part->AsFadeNode()) {
                    fade->GetRuntimeData().currentFade = 1.0f;
                    ++fades;
                }
                if (a_part->collisionObject) {
                    a_part->collisionObject.reset();
                    ++collisions;
                }
                for (int guard = 0; guard < 16; ++guard) {
                    auto* controller = a_part->GetControllers();
                    if (!controller) {
                        break;
                    }
                    a_part->RemoveController(controller);
                    ++controllers;
                }
            });
            // its texture swaps (a cover mod's cover for this book)
            if (const int swapped = Catalog::ApplySwaps(a_look, node); swapped > 0 || (!looks[a_look].swaps.empty() && !(looks[a_look].note && !looks[a_look].reading.empty()))) {
                logger::info("Book 3D: look {}: {} of its {} texture swap(s) put on", a_look, swapped, looks[a_look].swaps.size());
            }
            // a note's model lies folded (its reading pose comes from its animation): unfolded
            if (looks[a_look].note) {
                Notes::Unfold(node);
            }
            // every look the same size: its visible shapes measured (a box: particles, collision shells and
            // the like left out), its longest side scaled to fLookSize
            node->local = RE::NiTransform{};
            UpdateNode(node);
            RE::NiPoint3 lo{ 1e30f, 1e30f, 1e30f }, hi{ -1e30f, -1e30f, -1e30f };
            int          shapes = 0;
            Walk(node, [&](RE::NiAVObject* a_part) {
                auto* geo = a_part->AsTriShape();
                if (!geo || a_part->GetFlags().any(RE::NiAVObject::Flag::kHidden)) {
                    return;
                }
                std::string name = a_part->name.c_str() ? a_part->name.c_str() : "";
                std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (name.find("bound") != std::string::npos || name.find("dust") != std::string::npos || name.find("marker") != std::string::npos ||
                    name.starts_with("p_")) {
                    return;
                }
                const auto& b = a_part->worldBound;
                if (b.radius <= 0.0f) {
                    return;
                }
                lo = { std::min(lo.x, b.center.x - b.radius), std::min(lo.y, b.center.y - b.radius), std::min(lo.z, b.center.z - b.radius) };
                hi = { std::max(hi.x, b.center.x + b.radius), std::max(hi.y, b.center.y + b.radius), std::max(hi.z, b.center.z + b.radius) };
                ++shapes;
            });
            const auto& sizes = Settings::Get();
            RE::NiPoint3 centre = node->worldBound.center;
            float        longest = node->worldBound.radius * 2.0f;
            if (shapes > 0) {
                centre = { (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f };
                longest = std::max({ hi.x - lo.x, hi.y - lo.y, hi.z - lo.z });
            }
            const float fit = longest > 0.5f ? sizes.lookSize / longest : 1.0f;
            if (Debug()) {
                logger::info("Book 3D: look {}: {} fade node(s) set to always draw, {} collision object(s) and {} controller(s) removed; its longest side {:.1f} ({} shapes) -> x{:.2f}",
                    a_look, fades, collisions, controllers, longest, shapes, fit);
            }
            const auto& settings = Settings::Get();
            node->local.rotate = AxisRotation(0, Rad(settings.lookRotate[0])) * AxisRotation(1, Rad(settings.lookRotate[1])) *
                                 AxisRotation(2, Rad(settings.lookRotate[2]));
            node->local.translate = RE::NiPoint3{ settings.lookOffset[0], settings.lookOffset[1], settings.lookOffset[2] };
            // centred: its bound's centre (in its own space) moved onto the book's centre
            {
                const auto c = centre;  // measured above with an identity transform
                const auto r = node->local.rotate;
                const float k = settings.lookScale * fit;
                node->local.translate.x -= (r.entry[0][0] * c.x + r.entry[0][1] * c.y + r.entry[0][2] * c.z) * k;
                node->local.translate.y -= (r.entry[1][0] * c.x + r.entry[1][1] * c.y + r.entry[1][2] * c.z) * k;
                node->local.translate.z -= (r.entry[2][0] * c.x + r.entry[2][1] * c.y + r.entry[2][2] * c.z) * k;
            }
            node->local.scale = settings.lookScale * fit;
            node->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
            bookNode->AttachChild(node, true);
            s.lookNode = RE::NiPointer<RE::NiNode>(node);
            s.look = a_look;
            UpdateNode(s.book);
            UpdateNode(node);  // its own update too (with its parent set, its world place follows the book)
            {
                const auto& a = node->world.translate;
                const auto& b = s.book->world.translate;
                const float away = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
                if (away > 3.0f * Settings::Get().slideDistance) {
                    logger::warn("Book 3D: look {} is {:.0f} units from the book after its update (something in the model still places it): "
                                 "it may not be seen",
                        a_look, away);
                }
            }
            logger::info("Book 3D: look {} '{}' [{}] on the stage (radius {:.1f}, world ({:.1f},{:.1f},{:.1f}); book radius {:.1f})", a_look,
                looks[a_look].name, model, node->worldBound.radius, node->world.translate.x, node->world.translate.y, node->world.translate.z,
                s.book->worldBound.radius);
            return true;
        }

        // a look: fade nodes held fully visible (nothing on the menu fades them in), and its place worked
        // out from the book every frame: the book's own update does not always reach it (some models were
        // left at the scene's origin, out of sight)
        void KeepVisible()
        {
            if (auto& look = g_state.lookNode) {
                Walk(look.get(), [](RE::NiAVObject* a_part) {
                    if (auto* fade = a_part->AsFadeNode()) {
                        fade->GetRuntimeData().currentFade = 1.0f;
                    }
                });
                UpdateNode(look.get());
            }
        }

        // A new NiAlphaProperty: the game's own factory (the one its nif loader uses; AE 70684), blending off
        RE::NiAlphaProperty* NewAlphaProperty()
        {
            if (!REL::Module::IsAE()) {
                return nullptr;  // only looked up for AE
            }
            using func_t = RE::NiAlphaProperty*();
            static REL::Relocation<func_t> create{ REL::ID(70684) };
            return create();
        }

        // what each shape had before we made it see-through (put back when it is solid again)
        struct OwnAlpha
        {
            RE::NiPointer<RE::NiAlphaProperty> property;
            float                              material{ 1.0f };  // its material's alpha
        };
        std::map<RE::BSGeometry*, OwnAlpha> g_ownAlpha;
        // A material's own alpha, the first time we saw it. Materials are shared (the same book on a shelf)
        // and outlive the menu: a value of ours left on one must never be taken as its own.
        std::map<const void*, float> g_materialAlpha;
        // page shapes hidden while the book is see-through: the sheets under / over the open spread (their
        // text would show through it)
        std::set<RE::NiAVObject*> g_hiddenSheets;
        std::array<bool, 4>       g_spreadImage{ true, true, true, true };  // page images (0-3) of the open spread
        bool                      g_hideSheets{ false };                    // not while a page turns

        // the page image a "Base Page1-4" shape shows (-1: not a page shape)
        int PageImage(RE::BSGeometry* a_geometry)
        {
            const std::string_view name = a_geometry->name.c_str() ? a_geometry->name.c_str() : "";
            if (!name.starts_with("Base Page")) {
                return -1;
            }
            auto* shader = a_geometry->GetGeometryRuntimeData().shaderProperty.get();
            auto* base = shader ? shader->GetBaseMaterial() : nullptr;
            if (!base || base->GetType() != RE::BSShaderMaterial::Type::kLighting) {
                return -1;
            }
            int image = static_cast<RE::BSLightingShaderMaterialBase*>(base)->diffuseRenderTargetSourceIndex;
            if (image >= 0x69) {
                image -= 0x69;  // a render target id: the first page image's is 0x69
            }
            return image >= 0 && image < 4 ? image : -1;
        }

        // which page images show the open spread: the slot of its left page and the next one; and whether a
        // page is turning (then every sheet shows)
        void FindSpread()
        {
            g_hideSheets = false;
            g_spreadImage = { true, true, true, true };
            auto* api = Dbf::HasV10() ? Dbf::Api() : nullptr;
            const auto menu = Menu();
            if (!api || !menu || REL::Module::IsVR()) {
                return;
            }
            auto* holder = reinterpret_cast<RE::SimpleAnimationGraphManagerHolder*>(reinterpret_cast<std::uintptr_t>(menu.get()) + 0x30);
            bool  flipping = false;
            if (holder->GetGraphVariableBool(RE::BSFixedString("bPageFlipping"), flipping) && flipping) {
                return;
            }
            const int page = api->GetPage();
            int       left = -1;
            for (int slot = 0; slot < 4; ++slot) {
                if (page >= 0 && api->PageForSlot(slot) == page) {
                    left = slot;
                }
            }
            if (left < 0) {
                return;
            }
            g_spreadImage = { false, false, false, false };
            g_spreadImage[left] = true;
            if (left + 1 < 4) {
                g_spreadImage[left + 1] = true;
            }
            g_hideSheets = true;
        }

        // The world shows through the book, its pages included: each shape gets an alpha property that
        // blends (its own one copied, or a new one), and its shader's alpha is a_alpha (what the lighting
        // shader multiplies its colour's alpha by). At 1 every shape gets its own property back.
        void SetOpacity(RE::NiAVObject* a_model, float a_alpha)
        {
            const bool solid = a_alpha >= 0.999f;
            int        shapes = 0, made = 0;
            Walk(a_model, [&](RE::NiAVObject* a_part) {
                auto* geometry = a_part->AsGeometry();
                if (!geometry) {
                    return;
                }
                auto& data = geometry->GetGeometryRuntimeData();
                auto* shader = data.shaderProperty.get();
                if (!shader) {
                    return;
                }
                ++shapes;
                shader->alpha = solid ? 1.0f : a_alpha;
                // the sheets that are not the open spread: hidden while it is see-through
                const int  image = PageImage(geometry);
                const bool hide = !solid && image >= 0 && g_hideSheets && !g_spreadImage[image];
                if (hide && !geometry->GetAppCulled()) {
                    geometry->SetAppCulled(true);
                    g_hiddenSheets.insert(geometry);
                } else if (!hide && g_hiddenSheets.erase(geometry)) {
                    geometry->SetAppCulled(false);
                }
                const auto own = g_ownAlpha.find(geometry);
                if (solid) {
                    if (own != g_ownAlpha.end()) {
                        data.alphaProperty = own->second.property;
                        shader->SetMaterialAlpha(own->second.material);
                        g_ownAlpha.erase(own);
                    }
                    return;
                }
                if (own != g_ownAlpha.end()) {
                    // the material's alpha is what the lighting shader writes out (with blending: how much shows)
                    shader->SetMaterialAlpha(own->second.material * a_alpha);
                    return;
                }
                auto* blend = NewAlphaProperty();
                if (!blend) {
                    return;
                }
                if (const auto& before = data.alphaProperty) {
                    blend->alphaFlags = before->alphaFlags;  // its alpha test kept (leaves, page edges)
                    blend->alphaThreshold = before->alphaThreshold;
                }
                blend->SetAlphaBlending(true);
                blend->SetSrcBlendMode(RE::NiAlphaProperty::AlphaFunction::kSrcAlpha);
                blend->SetDestBlendMode(RE::NiAlphaProperty::AlphaFunction::kInvSrcAlpha);
                // its material's own alpha (remembered the first time: never a value of ours left on it)
                const auto* key = shader->GetBaseMaterial();
                const float material = g_materialAlpha.try_emplace(key, shader->QMaterialAlpha()).first->second;
                g_ownAlpha.emplace(geometry, OwnAlpha{ data.alphaProperty, material });
                data.alphaProperty = RE::NiPointer<RE::NiAlphaProperty>(blend);
                shader->SetMaterialAlpha(material * a_alpha);
                ++made;
            });
            if (made && !g_alphaLogged) {
                g_alphaLogged = true;
                logger::info("Book 3D: opacity {:.2f} on '{}': {} shape(s), {} given a blending alpha property", a_alpha, a_model->name.c_str(), shapes, made);
            } else if (!made && !solid && !g_alphaLogged && !REL::Module::IsAE()) {
                g_alphaLogged = true;
                logger::info("Book 3D: see-through needs Skyrim AE (1.6+)");
            }
        }

        void StepOpacity(float a_seconds)
        {
            auto&       s = g_state;
            const auto& settings = Settings::Get();
            const float target = g_seeThrough ? settings.seeThroughOpacity : settings.bookOpacity;
            const float step = a_seconds / 0.25f;
            g_alpha = g_alpha < target ? std::min(target, g_alpha + step) : std::max(target, g_alpha - step);
            if (g_alpha >= 0.999f && !g_alphaSet) {
                return;  // solid: the model is left as the game has it
            }
            FindSpread();
            SetOpacity(s.book, g_alpha);
            if (s.lookNode) {
                SetOpacity(s.lookNode.get(), g_alpha);
            }
            g_alphaSet = g_alpha < 0.999f;
        }

        // Ctrl+R: the book eases back to the default size and place (as R eases the turn back), then saved
        std::atomic<bool> g_placeReset{ false };

        void StepPlaceReset(float a_seconds)
        {
            if (!g_placeReset) {
                return;
            }
            auto&          settings = Settings::Get();
            const Settings defaults{};
            const float    k = 1.0f - std::exp(-std::clamp(a_seconds, 0.0001f, 0.1f) * settings.resetEase);
            float          left = std::abs(settings.bookScale - defaults.bookScale);
            settings.bookScale += (defaults.bookScale - settings.bookScale) * k;
            for (int i = 0; i < 3; ++i) {
                left = std::max(left, std::abs(settings.bookOffset[i] - defaults.bookOffset[i]));
                settings.bookOffset[i] += (defaults.bookOffset[i] - settings.bookOffset[i]) * k;
            }
            if (left < 0.01f || g_moving) {
                if (!g_moving) {
                    settings.bookOffset = defaults.bookOffset;
                    settings.bookScale = defaults.bookScale;
                }
                g_placeReset = false;
                settings.Save();
                logger::info("Book 3D: at ({:.2f}, {:.2f}, {:.2f}) x{:.2f} (saved)", settings.bookOffset[0], settings.bookOffset[1], settings.bookOffset[2],
                    settings.bookScale);
            }
        }

        // Ctrl + right drag: the book follows the mouse across the screen (fBookOffsetX left, Z up)
        void StepMove()
        {
            float dx = 0, dy = 0;
            {
                std::scoped_lock lock(g_moveLock);
                std::swap(dx, g_moveX);
                std::swap(dy, g_moveY);
            }
            auto&           settings = Settings::Get();
            constexpr float kUnitsPerPixel = 0.03f;
            settings.bookOffset[0] -= dx * kUnitsPerPixel;
            settings.bookOffset[2] -= dy * kUnitsPerPixel;
            if (g_moved.exchange(false)) {
                settings.Save();
                logger::info("Book 3D: moved to ({:.2f}, {:.2f}, {:.2f}) (saved as fBookOffsetX/Y/Z)", settings.bookOffset[0], settings.bookOffset[1],
                    settings.bookOffset[2]);
            }
        }

        std::atomic<bool> g_menuShown{ false };
        float             g_menuBlend{ 0.0f };  // 0: the game's place, 1: the menu's (eased between)
        constexpr float   kMenuMoveSeconds = 0.35f;

        float Ease(float a_t);

        // the pose we give the book: the game's + smaller / lower (with the menu) + turn + slide (call with the lock)
        void ApplyPose()
        {
            auto&           s = g_state;
            const auto&     settings = Settings::Get();
            const float     m = Ease(g_menuBlend);
            RE::NiTransform t = s.base;
            // turned around axes of the screen (the parent's space), through the book's centre
            t.rotate = AxisRotation(settings.pitchAxis, Rad(g_shownTurn.second)) * AxisRotation(settings.yawAxis, Rad(g_shownTurn.first)) * s.base.rotate;
            t.translate.x += settings.bookOffset[0] * m;
            t.translate.y += settings.bookOffset[1] * m;
            t.translate.z += settings.bookOffset[2] * m;
            Component(t.translate, settings.slideAxis) += s.slide;
            t.scale = s.base.scale * (1.0f + (settings.bookScale - 1.0f) * m);
            if (Same(t, s.written) && Same(s.book->local, s.written)) {
                return;  // nothing moved: no update (this runs every frame)
            }
            s.book->local = t;
            s.written = t;
            UpdateNode(s.book);
        }

        float Ease(float a_t) { return a_t * a_t * (3.0f - 2.0f * a_t); }

        void StartSlideOut(int a_next, int a_direction)
        {
            auto& s = g_state;
            s.nextLook = a_next;
            s.direction = a_direction < 0 ? -1 : 1;
            s.phase = Phase::kOut;
            s.timer = 0.0f;
        }
    }

    void OnOpened()
    {
        std::scoped_lock lock(g_lock);
        DetachLook();
        g_state = State{};
        StopTurn(true);
        g_shownTurn = { 0.0f, 0.0f };
        g_rotating = false;
    }

    void OnClosed()
    {
        std::scoped_lock lock(g_lock);
        DetachLook();
        ShowOwnParts(true);
        g_state = State{};
        g_rotating = false;
        g_moving = false;
        g_seeThrough = false;
        g_alpha = 1.0f;
        g_alphaSet = false;
        g_ownAlpha.clear();  // the shapes went with the menu
        g_hiddenSheets.clear();
        g_menuShown = false;  // the next book opens in the game's place (the menu says when it shows)
        g_menuBlend = 0.0f;
    }

    void SetMenuShown(bool a_shown) { g_menuShown = a_shown; }
}

// For mods laying things on the book (Side Notes): true while the book is not open - closing, closed,
// away for the New book tab, or opening again - so what lies on its pages can hide.
extern "C" __declspec(dllexport) bool EBM_IsBookClosed(const void* a_book)
{
    using namespace engine::Book3D;
    std::scoped_lock lock(g_lock);
    const auto&      s = g_state;
    return a_book && a_book == s.book && (s.phase != Phase::kNone || s.closedByKey || s.reopening > 0.0f);
}

// For mods laying things on the book (Side Notes): the book model's local rotation as the game set it,
// before our turn - what they lay out against, so as its children they turn with the book.
// a_book: the Book Menu's bookModel; a_out: 3x3, row by row. false: not a book we turn (use its own).
extern "C" __declspec(dllexport) bool EBM_GetBookBaseRotation(const void* a_book, float* a_out)
{
    using namespace engine::Book3D;
    std::scoped_lock lock(g_lock);
    const auto&      s = g_state;
    if (!a_book || !a_out || a_book != s.book || !s.haveBase) {
        return false;
    }
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            a_out[r * 3 + c] = s.base.rotate.entry[r][c];
        }
    }
    return true;
}

namespace engine::Book3D
{

    void Tick(float a_seconds)
    {
        std::scoped_lock lock(g_lock);
        auto&            s = g_state;
        auto*            book = BookModel();
        if (!book) {
            return;
        }
        if (book != s.book) {
            s = State{};  // a new model: nothing of ours is on it
            g_ownAlpha.clear();
            g_hiddenSheets.clear();
            s.book = book;
            s.written.scale = 0.0f;  // never equal to a real pose
        }
        // the game moved the book (flying in or out): that is the new base
        if (!s.haveBase || !Same(book->local, s.written)) {
            s.base = book->local;
            s.haveBase = true;
            if (++s.rebases == 1 || (Debug() && s.rebases % 600 == 0)) {
                logger::info("Book 3D: the game placed the book ({} time{}): local ({:.2f},{:.2f},{:.2f}) scale {:.3f}", s.rebases,
                    s.rebases == 1 ? "" : "s", s.base.translate.x, s.base.translate.y, s.base.translate.z, s.base.scale);
            }
        }

        g_shownTurn = StepTurn(a_seconds);
        s.reopening = std::max(0.0f, s.reopening - a_seconds);
        // to the menu's place while the menu shows, back to the game's while it is hidden
        const float menuStep = a_seconds / kMenuMoveSeconds;
        g_menuBlend = g_menuShown ? std::min(1.0f, g_menuBlend + menuStep) : std::max(0.0f, g_menuBlend - menuStep);
        const auto& settings = Settings::Get();
        const float dist = settings.slideDistance;
        s.timer += a_seconds;
        const float t = std::clamp(s.timer / settings.slideSeconds, 0.0f, 1.0f);
        switch (s.phase) {
        case Phase::kClosing:
            if (s.timer >= settings.closeSeconds) {
                s.phase = Phase::kClosed;
                logger::info("Book 3D: the book is closed (New book)");
                if (s.nextLook >= 0) {
                    StartSlideOut(s.nextLook, s.direction);  // a look was picked while it closed
                }
            }
            break;
        case Phase::kOut:
            s.slide = -s.direction * dist * Ease(t);
            if (t >= 1.0f) {
                s.timer = 0.0f;
                s.slide = s.direction * dist;  // the next one comes from the other side
                if (s.nextLook >= 0) {
                    ShowOwnParts(false);
                    if (!AttachLook(s.nextLook)) {
                        ShowOwnParts(true);  // nothing to show: the closed book comes back
                    }
                } else {
                    DetachLook();
                    ShowOwnParts(true);
                }
                s.phase = Phase::kIn;
            }
            break;
        case Phase::kIn:
            s.slide = s.direction * dist * (1.0f - Ease(t));
            if (t >= 1.0f) {
                s.slide = 0.0f;
                s.timer = 0.0f;
                if (s.look >= 0) {
                    s.phase = Phase::kShown;
                    logger::info("Book 3D: look {} in place", s.look);
                    if (!s.queued.empty()) {
                        const auto [next, dir] = s.queued.front();  // the next press, now this one has arrived
                        s.queued.pop_front();
                        if (next != s.look) {
                            StartSlideOut(next, dir);
                        }
                    }
                } else if (s.leaving) {
                    s.leaving = false;
                    SendBookEvent("Open");
                    s.phase = Phase::kOpening;
                } else {
                    s.phase = Phase::kClosed;
                    logger::info("Book 3D: the book is back (closed)");
                    if (!s.queued.empty()) {
                        const auto [next, dir] = s.queued.front();
                        s.queued.pop_front();
                        StartSlideOut(next, dir);
                    }
                }
            }
            break;
        case Phase::kOpening:
            if (s.timer >= settings.closeSeconds) {
                s.phase = Phase::kNone;
                logger::info("Book 3D: the book is open again");
            }
            break;
        default:
            break;
        }
        StepMove();
        StepPlaceReset(a_seconds);
        ApplyPose();
        KeepVisible();  // after the book moved: the look follows it
        StepOpacity(a_seconds);
        if (!s.loggedPose) {
            s.loggedPose = true;
            logger::info(
                "Book 3D: book model '{}' shown at scale x{:.2f}, offset ({:.1f},{:.1f},{:.1f}) (fBookScale / fBookOffsetX/Y/Z in the ini); "
                "world ({:.1f},{:.1f},{:.1f}) radius {:.1f}",
                book->name.c_str(), settings.bookScale, settings.bookOffset[0], settings.bookOffset[1], settings.bookOffset[2], book->world.translate.x,
                book->world.translate.y, book->world.translate.z, book->worldBound.radius);
        }
    }

    void BeginRotate(bool a_move)
    {
        if (a_move) {
            {
                std::scoped_lock lock(g_moveLock);
                g_moveX = g_moveY = 0;
            }
            g_moving = true;
            return;
        }
        {
            std::scoped_lock lock(g_turnLock);
            g_turn.resetting = false;
            g_turn.yawSpeed = g_turn.pitchSpeed = 0.0f;  // grabbed: it stops
        }
        g_rotating = true;
        if (Debug()) {
            logger::info("Book 3D: turning (right button)");
        }
    }

    void EndRotate()
    {
        if (g_moving.exchange(false)) {
            g_moved = true;
            return;
        }
        if (g_rotating.exchange(false) && Debug()) {
            std::scoped_lock lock(g_turnLock);
            logger::info("Book 3D: let go at yaw {:.1f}, pitch {:.1f} degrees, moving {:.0f} / {:.0f} degrees a second", g_turn.yaw, g_turn.pitch,
                g_turn.yawSpeed, g_turn.pitchSpeed);
        }
    }

    void RotateBy(float a_dx, float a_dy)
    {
        if (g_moving) {
            std::scoped_lock lock(g_moveLock);
            g_moveX += a_dx;
            g_moveY += a_dy;
            return;
        }
        if (!g_rotating) {
            return;
        }
        std::scoped_lock lock(g_turnLock);
        g_turn.pendingX += a_dx;
        g_turn.pendingY += a_dy;
    }

    bool Rotating() { return g_rotating || g_moving; }

    void ResetPlace()
    {
        g_placeReset = true;  // eased there in Tick (StepPlaceReset), then saved
        logger::info("Book 3D: going back to the default place and size");
    }

    void OnClosing()
    {
        std::scoped_lock lock(g_lock);
        g_seeThrough = false;
        if (g_alphaSet && g_state.book) {
            g_alpha = 1.0f;
            SetOpacity(g_state.book, 1.0f);  // the book's own look back (its materials are shared, saved nowhere)
            if (g_state.lookNode) {
                SetOpacity(g_state.lookNode.get(), 1.0f);
            }
            g_alphaSet = false;
            logger::info("Book 3D: solid again for closing");
        }
    }

    void ToggleSeeThrough()
    {
        g_seeThrough = !g_seeThrough;
        logger::info("Book 3D: see-through {}", g_seeThrough ? "on" : "off");
    }

    void ResetRotation()
    {
        std::scoped_lock lock(g_turnLock);
        g_turn.yawSpeed = g_turn.pitchSpeed = 0.0f;
        g_turn.resetting = true;
        logger::info("Book 3D: turning back from yaw {:.1f}, pitch {:.1f}", g_turn.yaw, g_turn.pitch);
    }

    void ToggleClosed()
    {
        std::scoped_lock lock(g_lock);
        auto&            s = g_state;
        if (!s.book || s.phase != Phase::kNone) {
            logger::info("Book 3D: close key ignored ({})", s.book ? "the New book tab is using the book" : "no book model");
            return;
        }
        s.closedByKey = !s.closedByKey;
        s.reopening = s.closedByKey ? 0.0f : Settings::Get().closeSeconds;
        SendBookEvent(s.closedByKey ? "Close" : "Open");
    }

    void EnterLooks()
    {
        std::scoped_lock lock(g_lock);
        auto&            s = g_state;
        if (!s.book) {
            logger::warn("Book 3D: New book: no book model on the menu");
            return;
        }
        if (s.phase != Phase::kNone) {
            logger::info("Book 3D: New book: already there (phase {})", static_cast<int>(s.phase));
            s.leaving = false;
            return;
        }
        StopTurn(true);
        s.nextLook = -1;
        s.leaving = false;
        s.timer = 0.0f;
        if (s.closedByKey) {
            s.phase = Phase::kClosed;  // already closed
        } else {
            SendBookEvent("Close");
            s.phase = Phase::kClosing;
        }
    }

    void ShowLook(int a_look, int a_direction)
    {
        std::scoped_lock lock(g_lock);
        auto&            s = g_state;
        switch (s.phase) {
        case Phase::kClosing:
            s.nextLook = a_look;  // slides once it is closed
            s.direction = a_direction < 0 ? -1 : 1;
            break;
        case Phase::kClosed:
        case Phase::kShown:
            StartSlideOut(a_look, a_direction);
            break;
        case Phase::kOut:
        case Phase::kIn:
            // one slide at a time: the press waits for the running one (only the last few are kept)
            s.queued.emplace_back(a_look, a_direction < 0 ? -1 : 1);
            while (s.queued.size() > 3) {
                s.queued.pop_front();
            }
            break;
        default:
            logger::info("Book 3D: look {} asked for outside the New book tab (phase {})", a_look, static_cast<int>(s.phase));
            break;
        }
    }

    void LeaveLooks()
    {
        std::scoped_lock lock(g_lock);
        auto&            s = g_state;
        switch (s.phase) {
        case Phase::kNone:
        case Phase::kOpening:
            return;
        case Phase::kClosing:
        case Phase::kClosed:
            // the book never left: it opens again where it is
            s.phase = Phase::kOpening;
            s.timer = 0.0f;
            s.nextLook = -1;
            if (!s.closedByKey) {
                SendBookEvent("Open");
            } else {
                s.phase = Phase::kNone;
            }
            return;
        case Phase::kOut:
            s.queued.clear();
            s.nextLook = -1;  // the book comes in instead
            s.leaving = !s.closedByKey;
            return;
        default:  // kIn, kShown
            s.queued.clear();
            s.leaving = !s.closedByKey;
            if (s.look >= 0) {
                StartSlideOut(-1, 1);  // the look goes, the book comes back
            }
            return;
        }
    }
}
