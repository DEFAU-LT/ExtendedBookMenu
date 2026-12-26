#include "Settings.h"

#include "SimpleIni.h"
#include "Version.h"

namespace
{
    std::string IniPath() { return std::format("Data/SKSE/Plugins/{}.ini", Version::PROJECT); }

    constexpr long kIniVersion = 7;  // 2, 4, 5: book size / place reset; 3: the menu starts hidden; 6: fLookSize is a side; 7: fBookOffsetZ

    std::uint32_t Key(CSimpleIniA& a_ini, const char* a_name, std::uint32_t a_default)
    {
        const auto v = a_ini.GetLongValue("Keys", a_name, static_cast<long>(a_default));
        return v > 0 && v < 0x100 ? static_cast<std::uint32_t>(v) : a_default;
    }
}

void Settings::Load()
{
    CSimpleIniA ini;
    ini.SetUnicode();
    ini.LoadFile(IniPath().c_str());

    toggleKey = Key(ini, "iToggleKey", toggleKey);
    closeKey = Key(ini, "iCloseKey", closeKey);
    prevLookKey = Key(ini, "iPrevLookKey", prevLookKey);
    nextLookKey = Key(ini, "iNextLookKey", nextLookKey);
    const long iniVersion = ini.GetLongValue("General", "iIniVersion", 1);
    if (iniVersion >= 3) {
        startVisible = ini.GetBoolValue("General", "bStartVisible", startVisible);
    }
    debug = ini.GetBoolValue("General", "bDebug", debug);
    libraryAutoUpdate = ini.GetBoolValue("Library", "bAutoUpdate", libraryAutoUpdate);
    libraryShelves = ini.GetBoolValue("Library", "bShelves", libraryShelves);
    libraryAnyHouse = ini.GetBoolValue("Library", "bAnyHouse", libraryAnyHouse);
    textScale = std::clamp(static_cast<float>(ini.GetDoubleValue("General", "fTextScale", textScale)), 0.8f, 1.6f);

    rotateSpeed = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fRotateSpeed", rotateSpeed)), 0.01f, 5.0f);
    rotateFriction = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fRotateFriction", rotateFriction)), 0.1f, 50.0f);
    resetEase = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fResetEase", resetEase)), 0.5f, 50.0f);
    yawAxis = std::clamp(static_cast<int>(ini.GetLongValue("Book3D", "iYawAxis", yawAxis)), 0, 2);
    pitchAxis = std::clamp(static_cast<int>(ini.GetLongValue("Book3D", "iPitchAxis", pitchAxis)), 0, 2);
    slideAxis = std::clamp(static_cast<int>(ini.GetLongValue("Book3D", "iSlideAxis", slideAxis)), 0, 2);
    slideDistance = static_cast<float>(ini.GetDoubleValue("Book3D", "fSlideDistance", slideDistance));
    slideSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fSlideSeconds", slideSeconds)), 0.05f, 3.0f);

    closeSeconds = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fCloseSeconds", closeSeconds)), 0.0f, 5.0f);
    lookRotate[0] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookRotateX", lookRotate[0]));
    lookRotate[1] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookRotateY", lookRotate[1]));
    lookRotate[2] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookRotateZ", lookRotate[2]));
    lookScale = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fLookScale", lookScale)), 0.05f, 20.0f);
    if (iniVersion >= 6) {
        lookSize = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fLookSize", lookSize)), 1.0f, 200.0f);
    }
    lookOffset[0] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookOffsetX", lookOffset[0]));
    lookOffset[1] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookOffsetY", lookOffset[1]));
    lookOffset[2] = static_cast<float>(ini.GetDoubleValue("Book3D", "fLookOffsetZ", lookOffset[2]));
    // ini version 2: the book's size and place were changed (the old values are dropped once)
    if (iniVersion >= 5) {
        bookScale = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fBookScale", bookScale)), 0.2f, 3.0f);
        bookOffset[0] = static_cast<float>(ini.GetDoubleValue("Book3D", "fBookOffsetX", bookOffset[0]));
        bookOffset[1] = static_cast<float>(ini.GetDoubleValue("Book3D", "fBookOffsetY", bookOffset[1]));
        if (iniVersion >= 7) {
            bookOffset[2] = static_cast<float>(ini.GetDoubleValue("Book3D", "fBookOffsetZ", bookOffset[2]));
        } else {
            logger::info("Settings: an older ini: the book's height goes back to the default (centred between the bars)");
        }
    } else {
        logger::info("Settings: an older ini: the book's size and place go back to the defaults");
    }
    if (iniVersion < 3) {
        logger::info("Settings: an older ini: the menu now starts hidden (bStartVisible)");
    }

    bookOpacity = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fBookOpacity", bookOpacity)), 0.05f, 1.0f);
    seeThroughOpacity = std::clamp(static_cast<float>(ini.GetDoubleValue("Book3D", "fSeeThroughOpacity", seeThroughOpacity)), 0.05f, 1.0f);
    seeThroughKey = static_cast<std::uint32_t>(ini.GetLongValue("Keys", "iSeeThroughKey", static_cast<long>(seeThroughKey)));
    coverBack = ini.GetBoolValue("Book3D", "bCoverBack", coverBack);
    picturesFolder = ini.GetValue("Pictures", "sFolder", picturesFolder.c_str());
    pictureSmall = std::clamp(static_cast<int>(ini.GetLongValue("Pictures", "iSmallWidth", pictureSmall)), 20, 1000);
    pictureHalf = std::clamp(static_cast<int>(ini.GetLongValue("Pictures", "iHalfWidth", pictureHalf)), 20, 1000);
    pictureFull = std::clamp(static_cast<int>(ini.GetLongValue("Pictures", "iFullWidth", pictureFull)), 20, 1000);
    Save();
    logger::info("Settings: toggle key 0x{:X}, close key 0x{:X}, looks keys 0x{:X}/0x{:X}, start visible {}, debug {}", toggleKey, closeKey,
        prevLookKey, nextLookKey, startVisible, debug);
    logger::info("Settings: turn {:.2f} deg/px (slows {:.1f}, back {:.1f}), axes yaw {} pitch {} slide {} ({:.1f} units, {:.2f} s); pictures in Data/{}",
        rotateSpeed, rotateFriction, resetEase, yawAxis, pitchAxis, slideAxis, slideDistance, slideSeconds, picturesFolder);
    logger::info("Settings: book x{:.2f} moved ({:.1f},{:.1f},{:.1f}); looks x{:.2f} turned ({:.0f},{:.0f},{:.0f}) moved ({:.1f},{:.1f},{:.1f})", bookScale,
        bookOffset[0], bookOffset[1], bookOffset[2], lookScale, lookRotate[0], lookRotate[1], lookRotate[2], lookOffset[0], lookOffset[1], lookOffset[2]);
}

void Settings::Save() const
{
    CSimpleIniA ini;
    ini.SetUnicode();
    ini.SetLongValue("General", "iIniVersion", kIniVersion, "; do not change");
    ini.SetBoolValue("General", "bStartVisible", startVisible, "; the menu shows when a book opens (false: press the toggle key)");
    ini.SetDoubleValue("General", "fTextScale", textScale, "; the menu's text size: times the normal size (0.8 - 1.6)");
    ini.SetBoolValue("Library", "bAutoUpdate", libraryAutoUpdate, "; a library book's copies in other saves take its newer text by themselves (false: the Update from library button)");
    ini.SetBoolValue("Library", "bShelves", libraryShelves, "; library books go on the bookshelves of the houses you own");
    ini.SetBoolValue("Library", "bAnyHouse", libraryAnyHouse, "; testing: any interior counts as your house");
    ini.SetBoolValue("General", "bDebug", debug, "; detailed logging in My Games\\Skyrim Special Edition\\SKSE\\ExtendedBookMenu.log");
    ini.SetLongValue("Keys", "iToggleKey", static_cast<long>(toggleKey),
        "; DirectX scan codes (https://www.creationkit.com/index.php?title=Input_Script#DXScanCodes)\n; show / hide the menu (default 35 = H)");
    ini.SetLongValue("Keys", "iCloseKey", static_cast<long>(closeKey), "; close / open the book (default 24 = O)");
    ini.SetLongValue("Keys", "iPrevLookKey", static_cast<long>(prevLookKey), "; New book: previous look (default 30 = A)");
    ini.SetLongValue("Keys", "iNextLookKey", static_cast<long>(nextLookKey), "; New book: next look (default 32 = D)");
    ini.SetLongValue("Keys", "iSeeThroughKey", static_cast<long>(seeThroughKey), "; the book see-through / solid, to draw what is behind it (default 20 = T)");
    ini.SetDoubleValue("Book3D", "fRotateSpeed", rotateSpeed, "; right-button drag on the book: degrees per pixel");
    ini.SetDoubleValue("Book3D", "fRotateFriction", rotateFriction, "; let go while turning: it keeps spinning and slows down (higher: stops sooner)");
    ini.SetDoubleValue("Book3D", "fResetEase", resetEase, "; R: how fast it eases back to the front (higher: faster)");
    ini.SetLongValue("Book3D", "iYawAxis", yawAxis, "; axes of the screen (0 across, 1 into it, 2 up): a sideways drag spins the book around this one");
    ini.SetLongValue("Book3D", "iPitchAxis", pitchAxis, "; an up/down drag tilts it around this one");
    ini.SetLongValue("Book3D", "iSlideAxis", slideAxis, "; New book: the axis the book slides along to leave the screen");
    ini.SetDoubleValue("Book3D", "fSlideDistance", slideDistance, "; world units it slides (negative: the other way)");
    ini.SetDoubleValue("Book3D", "fSlideSeconds", slideSeconds, "; seconds a slide takes");
    ini.SetDoubleValue("Book3D", "fCloseSeconds", closeSeconds, "; New book: seconds the book's close / open animation takes");
    ini.SetDoubleValue("Book3D", "fLookRotateX", lookRotate[0],
        "; New book: a look's model turned this many degrees around x / y / z to face you (models lie as they do in the world)");
    ini.SetDoubleValue("Book3D", "fLookRotateY", lookRotate[1]);
    ini.SetDoubleValue("Book3D", "fLookRotateZ", lookRotate[2]);
    ini.SetDoubleValue("Book3D", "fLookSize", lookSize, "; New book: every model is scaled so its longest side is this long (world units)");
    ini.SetDoubleValue("Book3D", "fLookScale", lookScale, "; and then times this");
    ini.SetDoubleValue("Book3D", "fLookOffsetX", lookOffset[0], "; a look's model moved from the book's centre (to centre it)");
    ini.SetDoubleValue("Book3D", "fLookOffsetY", lookOffset[1]);
    ini.SetDoubleValue("Book3D", "fLookOffsetZ", lookOffset[2]);
    ini.SetDoubleValue("Book3D", "fBookScale", bookScale, "; the book on screen: times the size the game gives it (1 = vanilla)");
    ini.SetDoubleValue("Book3D", "fBookOffsetX", bookOffset[0], "; the book moved while the menu shows: x LEFT, y away from you, z up (world units; 0 = vanilla)");
    ini.SetDoubleValue("Book3D", "fBookOffsetY", bookOffset[1]);
    ini.SetDoubleValue("Book3D", "fBookOffsetZ", bookOffset[2]);
    ini.SetDoubleValue("Book3D", "fBookOpacity", bookOpacity, "; the book's opacity: below 1 the world shows through it (0.05 - 1)");
    ini.SetDoubleValue("Book3D", "fSeeThroughOpacity", seeThroughOpacity, "; its opacity while the see-through key is on");
    ini.SetBoolValue("Book3D", "bCoverBack", coverBack, "; New book: the covers in the list come from each model's texture; true: take the other side");
    ini.SetValue("Pictures", "sFolder", picturesFolder.c_str(), "; under Data: PNG pictures for the Pictures tab");
    ini.SetLongValue("Pictures", "iSmallWidth", pictureSmall, "; width on the page, in page pixels");
    ini.SetLongValue("Pictures", "iHalfWidth", pictureHalf);
    ini.SetLongValue("Pictures", "iFullWidth", pictureFull);
    if (ini.SaveFile(IniPath().c_str()) < 0) {
        logger::warn("Settings: could not write {}", IniPath());
    }
}
