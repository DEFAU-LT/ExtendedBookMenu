#pragma once

// ExtendedBookMenu.ini (Data/SKSE/Plugins). Rewritten with all keys on every start, so new settings
// appear with their defaults; also changed from the SKSE Menu Framework page (engine/SettingsMenu).

struct Settings
{
    static Settings& Get()
    {
        static Settings instance;
        return instance;
    }

    void Load();
    void Save() const;
    void ResetToDefaults() { *this = Settings{}; }  // the in-game settings page

    // keys (DirectX scan codes)
    std::uint32_t toggleKey = 0x23;    // H: show / hide the menu (Tab would close the book)
    std::uint32_t closeKey = 0x18;     // O: close / open the book (its own animation)
    std::uint32_t prevLookKey = 0x1E;  // A: New book: the previous look
    std::uint32_t nextLookKey = 0x20;  // D: New book: the next look
    std::uint32_t seeThroughKey = 0x14;  // T: the book see-through / solid
    bool          startVisible = false;  // the menu shows when a book opens (else: the toggle key)
    float         textScale = 1.0f;      // the menu's text: times its size (bigger text on big or far screens)

    // the book on screen (3D)
    float rotateSpeed = 0.35f;     // degrees per pixel of a right-button drag
    float rotateFriction = 3.0f;   // let go: how fast the spin slows down (higher: stops sooner)
    float resetEase = 7.0f;        // R: how fast it eases back to the front
    int   yawAxis = 2;             // axes of the screen (0 x across, 1 y into it, 2 z up): a sideways drag spins around this one
    int   pitchAxis = 0;           // an up/down drag tilts around this one
    int   slideAxis = 0;          // the axis the book slides along when it leaves the screen
    float slideDistance = 60.0f;  // world units it slides (negative: the other way)
    float slideSeconds = 0.4f;
    float closeSeconds = 0.8f;                    // New book: the book's close / open animation takes this long
    std::array<float, 3> lookRotate{ 0, 0, 0 };   // a look's model on the stage: degrees around x, y, z (models lie as in the world)
    float                lookScale = 1.0f;         // times fLookSize
    float                lookSize = 30.0f;         // every look is scaled so its longest side is this long (world units)
    std::array<float, 3> lookOffset{ 0, 0, 0 };    // a look's model moved from the book's centre (the book's own units)
    float                bookScale = 1.0f;         // the book on screen: times the size the game gives it
    std::array<float, 3> bookOffset{ 0.8f, 0, -1.4f };  // and moved (x right, y away from you, z up; world units)
    float                bookOpacity = 1.0f;        // the book's opacity (below 1: the world shows through it)
    float                seeThroughOpacity = 0.35f;  // with the see-through key

    bool coverBack = false;  // New book covers: the other side of the model (when they show the back)

    // pictures for the Pictures tab (PNG: the game's image loader finds PNGs by path)
    std::string picturesFolder = "Textures/DynamicBookFramework/Pictures";
    int         pictureSmall = 120;  // width in page pixels
    int         pictureHalf = 200;
    int         pictureFull = 300;

    // My library
    bool libraryAutoUpdate = true;   // a library book's copies take its newer text by themselves (else: Update from library)
    bool libraryShelves = true;      // library books go on the bookshelves of the houses the player owns
    bool libraryAnyHouse = false;    // debug: any interior counts as the player's house

    bool debug = false;  // detailed logging (ExtendedBookMenu.log)
};
