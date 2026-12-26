#pragma once
// stand-in for RE/Skyrim.h (CommonLibSSE-NG v20): only what the plugin uses, same signatures.
#include <array>
#include <functional>
#include <map>
#include <vector>
#include <cstring>
#include <memory>
#include <cstdint>
#include <string_view>

#include "REL/Relocation.h"

namespace RE
{
    using FormID = std::uint32_t;

    class BSFixedString
    {
    public:
        BSFixedString() = default;
        template <class T>
        BSFixedString(const T&) {}
        [[nodiscard]] const char* c_str() const;
        friend bool               operator==(const BSFixedString&, const BSFixedString&);
        friend bool               operator<(const BSFixedString&, const BSFixedString&);
    };

    template <class T>
    class BSTEventSink;
    template <class T>
    class GPtr
    {
    public:
        T*       get() const;
        T*       operator->() const;
        explicit operator bool() const;
    };

    // ---------------------------------------------------------------- Scaleform
    struct GFxKey
    {
        enum Code : std::uint32_t
        {
            kVoidSymbol = 0,
            kBackspace = 8,
            kTab = 9,
            kReturn = 13,
            kShift = 16,
            kControl = 17,
            kEscape = 27,
            kEnd = 35,
            kHome = 36,
            kLeft = 37,
            kUp = 38,
            kRight = 39,
            kDown = 40,
            kDelete = 46
        };
    };

    struct GFxSpecialKeysState
    {
        std::uint8_t states{ 0 };
    };

    class GFxEvent
    {
    public:
        enum class EventType : std::uint32_t
        {
            kNone,
            kMouseMove,
            kMouseDown,
            kMouseUp,
            kMouseWheel,
            kKeyDown,
            kKeyUp,
            kSceneResize,
            kSetFocus,
            kKillFocus,
            kDoShowMouse,
            kDoHideMouse,
            kDoSetMouseCursor,
            kCharEvent,
            kIMEEvent
        };
        GFxEvent(EventType a_type = EventType::kNone);
        EventType type;
    };

    class GFxKeyEvent : public GFxEvent
    {
    public:
        GFxKeyEvent(EventType a_eventType = EventType::kNone, GFxKey::Code a_keyCode = GFxKey::kVoidSymbol, std::uint8_t a_asciiCode = 0,
            std::uint32_t a_wcharCode = 0, GFxSpecialKeysState a_specialKeyState = {}, std::uint8_t a_keyboardIndex = 0);
    };

    class GFxCharEvent : public GFxEvent
    {
    public:
        GFxCharEvent(EventType a_eventType, std::uint32_t a_wcharCode, std::uint8_t a_keyboardIndex = 0);
    };

    class GFxFunctionHandler;

    class GFxValue
    {
    public:
        GFxValue() = default;
        GFxValue(double);
        GFxValue(bool);
        void                        PushBack(const GFxValue&);
        void                        SetString(const char*);
        void                        SetNumber(double);
        void                        SetBoolean(bool);
        [[nodiscard]] bool          IsString() const;
        [[nodiscard]] bool          IsStringW() const;
        [[nodiscard]] bool          IsNumber() const;
        [[nodiscard]] bool          IsBool() const;
        [[nodiscard]] bool          IsArray() const;
        [[nodiscard]] const char*   GetString() const;
        [[nodiscard]] const wchar_t* GetStringW() const;
        [[nodiscard]] double        GetNumber() const;
        [[nodiscard]] bool          GetBool() const;
        [[nodiscard]] std::uint32_t GetArraySize() const;
        bool                        GetElement(std::uint32_t, GFxValue*) const;
        bool                        SetMember(const char*, const GFxValue&);
        [[nodiscard]] bool          IsObject() const;
        bool                        Invoke(const char* a_name, GFxValue* a_result, const GFxValue* a_args, std::uint32_t a_count);
    };

    class GFxMovie
    {
    public:
        bool Invoke(const char* a_methodName, GFxValue* a_result, const GFxValue* a_args, std::uint32_t a_numArgs);
        void CreateString(GFxValue* a_value, const char* a_string);
        void CreateArray(GFxValue* a_value);
        void CreateObject(GFxValue* a_value, const char* a_className = nullptr, const GFxValue* a_args = nullptr, std::uint32_t a_numArgs = 0);
        void CreateFunction(GFxValue* a_value, GFxFunctionHandler* a_function, void* a_userData = nullptr);
        bool GetVariable(GFxValue* a_val, const char* a_path) const;
    };
    template <class T>
    struct GRect
    {
        T left, top, right, bottom;
    };
    using GRectF = GRect<float>;

    class GFxMovieView : public GFxMovie
    {
    public:
        enum class HEResult : std::uint32_t { kNotHandled, kHandled };
        HEResult HandleEvent(const GFxEvent& a_event);
        GRectF   GetVisibleFrameRect() const;
        void     InvokeNoReturn(const char* a_methodName, const GFxValue* a_args, std::uint32_t a_numArgs);
    };

    class GFxFunctionHandler
    {
    public:
        struct Params
        {
            GFxValue*     retVal;
            GFxMovie*     movie;
            GFxValue*     thisPtr;
            GFxValue*     argsWithThisRef;
            GFxValue*     args;
            std::uint32_t argCount;
            void*         userData;
        };
        virtual ~GFxFunctionHandler() = default;
        virtual void Call(Params& a_params) = 0;
    };


    // ---------------------------------------------------------------- NetImmerse (BookScene)
    struct NiPoint3
    {
        float x{ 0 }, y{ 0 }, z{ 0 };
        NiPoint3() = default;
        NiPoint3(float a_x, float a_y, float a_z) : x(a_x), y(a_y), z(a_z) {}
    };
    struct NiMatrix3
    {
        float     entry[3][3];
        NiMatrix3 operator*(const NiMatrix3& a_rhs) const;
    };
    class NiTransform
    {
    public:
        NiPoint3  operator*(const NiPoint3& a_point) const;
        NiMatrix3 rotate;
        NiPoint3  translate;
        float     scale;
    };
    class NiRTTI
    {
    public:
        [[nodiscard]] const char* GetName() const;
    };
    template <class T>
    class NiPointer
    {
    public:
        NiPointer() = default;
        template <class Y>
        explicit NiPointer(Y* a_rhs);
        void     reset();
        T*       get() const;
        T*       operator->() const;
        explicit operator bool() const;
        friend bool operator!=(const NiPointer&, std::nullptr_t);
        friend bool operator!=(std::nullptr_t, const NiPointer&);
        friend bool operator==(const NiPointer&, std::nullptr_t);
    };
    class NiNode;
    class BSGeometry;
    class BSTriShape;
    class NiTexture
    {
    public:
        virtual ~NiTexture() = default;
        BSFixedString name;
    };
    class NiSourceTexture : public NiTexture
    {
    public:
        void* rendererTexture;
    };
    template <class To, class From>
    To netimmerse_cast(From* a_from);
    void free(void* a_ptr);
    class BSShaderManager
    {
    public:
        static void GetTexture(const char* a_path, bool a_demand, NiPointer<NiTexture>& a_textureOut, bool a_isHeightMap);
    };
    struct NiUpdateData
    {
        float time{ 0 };
    };
    struct NiBound
    {
        NiPoint3 center;
        float    radius;
    };
    class NiAlphaProperty
    {
    public:
        enum class AlphaFunction { kOne, kZero, kSrcColor, kInvSrcColor, kDestColor, kInvDestColor, kSrcAlpha, kInvSrcAlpha };
        bool GetAlphaBlending() const;
        void SetAlphaBlending(bool a_enable);
        void SetSrcBlendMode(AlphaFunction a_mode);
        void SetDestBlendMode(AlphaFunction a_mode);
        std::uint16_t alphaFlags;
        std::uint8_t  alphaThreshold;
    };
    struct NiPoint2
    {
        float x{ 0 };
        float y{ 0 };
    };
    class BSShaderMaterial
    {
    public:
        enum class Type { kBase = 0, kEffect = 1, kLighting = 2 };
        virtual ~BSShaderMaterial() = default;
        virtual Type              GetType() const;
        virtual BSShaderMaterial* Create();
        virtual void              CopyMembers(BSShaderMaterial* a_other);
        NiPoint2                  texCoordOffset[2];
        NiPoint2                  texCoordScale[2];
    };
    class BSTextureSet
    {
    public:
        struct Textures
        {
            enum Texture : std::uint32_t { kDiffuse = 0 };
        };
        using Texture = Textures::Texture;
        virtual const char* GetTexturePath(Texture a_texture) = 0;
    };
    class BSLightingShaderMaterialBase : public BSShaderMaterial
    {
    public:
        NiPointer<NiSourceTexture> diffuseTexture;
        std::int32_t               diffuseRenderTargetSourceIndex;
        NiPointer<BSTextureSet>    textureSet;
        virtual void               OnLoadTextureSet(std::uint64_t a_arg1, BSTextureSet* a_textureSet);
        virtual void               ClearTextures();
    };
    class BSEffectShaderMaterial : public BSShaderMaterial
    {
    public:
        NiPointer<NiSourceTexture> sourceTexture;
        BSFixedString              sourceTexturePath;
    };
    class BSShaderProperty
    {
    public:
        float             alpha;
        virtual void      SetMaterialAlpha(float a_alpha);
        virtual float     QMaterialAlpha();
        BSShaderMaterial* GetBaseMaterial();
        void              SetMaterial(BSShaderMaterial* a_material, bool a_unk1);
        virtual NiSourceTexture* GetBaseTexture();
        virtual bool             SetupGeometry(class BSGeometry* a_geometry);
        virtual bool             FinishSetupGeometry(class BSGeometry* a_geometry);
    };
    class GImageInfoBase
    {
    public:
        void Release();
    };
    class BSScaleformImageLoader
    {
    public:
        virtual GImageInfoBase* LoadImage(const char* a_url);
        std::map<std::uint32_t, int> textures;
    };
    class BSScaleformManager
    {
    public:
        static BSScaleformManager*     GetSingleton();
        GPtr<BSScaleformImageLoader>   imageLoader;
    };
    class NiStringExtraData
    {
    public:
        const char* value;
    };
    class NiAVObject
    {
    public:
        template <class T>
        T* GetExtraData(const BSFixedString& a_key) const;
        virtual const NiRTTI* GetRTTI() const;
        virtual NiNode*       AsNode();
        virtual class BSFadeNode* AsFadeNode();
        virtual BSGeometry*   AsGeometry();
        NiAVObject*           GetObjectByName(const BSFixedString& a_name);
        virtual BSTriShape*   AsTriShape();
        BSFixedString         name;
        class NiTimeController* GetControllers() const;
        void                  RemoveController(class NiTimeController* a_controller);
        NiPointer<class NiCollisionObject> collisionObject;
        NiTransform           local;
        NiTransform           world;
        NiBound               worldBound;
        void                  Update(NiUpdateData& a_data);
        [[nodiscard]] bool    GetAppCulled() const;
        void                  SetAppCulled(bool a_cull);
        class NiObject*       Clone();
        NiNode*               parent;
        enum class Flag : std::uint32_t { kNone = 0, kHidden = 1 << 0, kAlwaysDraw = 1 << 11, kIgnoreFade = 1 << 15 };
        struct Flags
        {
            void set(Flag);
            void reset(Flag);
            [[nodiscard]] bool any(Flag) const;
        };
        Flags& GetFlags();
    };
    class NiNode : public NiAVObject
    {
    public:
        static NiNode*                      Create(std::uint16_t a_arrBufLen = 0);
        std::vector<NiPointer<NiAVObject>>& GetChildren();
        void                                AttachChild(NiAVObject* a_child, bool a_firstAvail = false);
        void                                DetachChild(NiAVObject* a_child);
    };
    class BSFadeNode : public NiNode
    {
    public:
        struct RUNTIME_DATA
        {
            float currentFade;
        };
        RUNTIME_DATA& GetRuntimeData();
    };
    class NiObject : public NiAVObject
    {
    };
    class NiControllerSequence
    {
    public:
        bool                         Activate(std::uint8_t, bool, float, float, NiControllerSequence*, bool);
        virtual bool                 Deactivate(float a_easeOutTime, bool a_transition);
        [[nodiscard]] bool           Animating() const noexcept;
    };
    class NiControllerManager;
    class NiTimeController
    {
    public:
        NiPointer<NiTimeController>          next;
        virtual NiControllerManager*         AsNiControllerManager();
    };
    class NiControllerManager : public NiTimeController
    {
    public:
        NiControllerSequence*                          GetSequenceByName(std::string_view a_name);
        std::map<BSFixedString, NiControllerSequence*> stringMap;
    };
    namespace BSResource
    {
        enum class ErrorCode { kNone = 0 };
    }
    namespace BSModelDB
    {
        struct DBTraits
        {
            struct ArgsType
            {
                std::uint32_t LODmult{ 0 };
            };
        };
        BSResource::ErrorCode Demand(const char* a_modelPath, NiPointer<NiNode>& a_modelOut, const DBTraits::ArgsType& a_args);
    }
    namespace BSGraphics
    {
        struct RenderTargetData
        {
            void*                                 texture;
            void*                                 textureCopy;
            struct ID3D11RenderTargetViewStub*    RTV;
        };
        struct DeviceContextStub
        {
            virtual void ClearRenderTargetView(ID3D11RenderTargetViewStub* a_renderTargetView, const float a_colorRGBA[4]) = 0;
        };
        struct RendererData
        {
            void*              forwarder;
            DeviceContextStub* context;
            RenderTargetData   renderTargets[120];
        };
        class Renderer
        {
        public:
            [[nodiscard]] static RendererData* GetRendererDataSingleton();
        };
        struct VertexDesc
        {
            std::uint64_t desc;
        };
        struct TriShape
        {
            std::uint8_t*  rawVertexData;
            std::uint16_t* rawIndexData;
        };
    }
    class NiTransform;
    NiTransform operator*(const NiTransform&, const NiTransform&);
    class NiSkinPartition
    {
    public:
        class Partition
        {
        public:
            BSGraphics::VertexDesc vertexDesc;
            std::uint16_t*         bones;
            std::uint16_t*         triList;
            std::uint16_t          vertices, triangles, numBones, bonesPerVertex;
            BSGraphics::TriShape*  buffData;
        };
        std::uint32_t numPartitions;
        Partition*    partitions;
        std::uint32_t vertexCount;
    };
    class NiSkinData
    {
    public:
        const NiTransform&   GetBoneDataSkinToBone(std::uint32_t a_idx) const;
        const std::uint32_t& GetBoneCount() const;
    };
    class NiSkinInstance
    {
    public:
        NiPointer<NiSkinData>      skinData;
        NiPointer<NiSkinPartition> skinPartition;
        NiAVObject**               bones;
    };
    class BSGeometry : public NiAVObject
    {
    public:
        struct GEOMETRY_RUNTIME_DATA
        {
            NiPointer<class NiAlphaProperty>  alphaProperty;
            NiPointer<class BSShaderProperty> shaderProperty;
            NiPointer<NiSkinInstance> skinInstance;
            BSGraphics::TriShape*     rendererData;
            BSGraphics::VertexDesc    vertexDesc;
        };
        GEOMETRY_RUNTIME_DATA& GetGeometryRuntimeData();
    };
    class BSTriShape : public BSGeometry
    {
    public:
        struct TRISHAPE_RUNTIME_DATA
        {
            std::uint16_t triangleCount;
            std::uint16_t vertexCount;
        };
        TRISHAPE_RUNTIME_DATA& GetTrishapeRuntimeData();
    };
    class NiFrustum
    {
    public:
        float fLeft, fRight, fTop, fBottom, fNear, fFar;
        bool  bOrtho;
    };
    class NiCamera : public NiAVObject
    {
    public:
        struct RUNTIME_DATA2
        {
            NiFrustum viewFrustum;
        };
        RUNTIME_DATA2& GetRuntimeData2();
        bool WindowPointToRay(std::int32_t a_x, std::int32_t a_y, NiPoint3& a_origin, NiPoint3& a_dir, float a_windowWidth, float a_windowHeight);
        bool WorldPtToScreenPt3(const NiPoint3& a_point, float& a_xOut, float& a_yOut, float& a_zOut, float a_zeroTolerance);
    };
    class MenuCursor
    {
    public:
        struct RUNTIME_DATA
        {
            float        cursorPosX, cursorPosY, safeZoneX, safeZoneY, screenWidthX, screenWidthY;
            std::int32_t showCursorCount;
        };
        static MenuCursor* GetSingleton();
        RUNTIME_DATA&      GetRuntimeData();
        void               SetCursorVisibility(bool a_visible);
    };
    class UIRenderManager
    {
    public:
        static UIRenderManager* GetSingleton();
        NiPointer<NiCamera>     camera;
    };

    // ---------------------------------------------------------------- forms / menus
    class BSString
    {
    public:
        [[nodiscard]] const char* c_str() const;
        BSString& operator=(const char* a_rhs);
    };

    namespace BSContainer
    {
        enum class ForEachResult { kContinue, kStop };
    }

    enum class FormType : std::uint8_t { None = 0, Activator = 24, Book = 27, Container = 28, NPC = 43, Reference = 61 };

    class TESForm
    {
    public:
        struct RecordFlags
        {
            enum RecordFlag : std::uint32_t { kDeleted = 1 << 5, kTemporary = 1 << 14 };
        };
        struct ChangeFlags
        {
            enum ChangeFlag : std::uint32_t { kFlags = 1 << 0 };
        };
        [[nodiscard]] FormID   GetFormID() const;
        [[nodiscard]] FormType GetFormType() const;
        [[nodiscard]] bool     Is(FormType a_type) const;
        [[nodiscard]] bool     IsDeleted() const;
        virtual bool           AddChange(std::uint32_t a_changeFlags);
        static TESForm*        LookupByID(FormID a_formID);
        template <class T>
        T*       As();
        template <class T>
        const T* As() const;
        template <class T>
        static T* LookupByID(FormID a_formID);
        [[nodiscard]] class TESFile* GetFile(std::int32_t a_idx = -1) const;
        [[nodiscard]] FormID         GetLocalFormID() const;
        std::uint32_t formFlags;
    };

    class BGSKeyword;
    template <class T>
    class BSTSmallArrayStub : public std::vector<T>
    {
    };
    class BGSSoundDescriptorForm;
    class TESObjectSTAT
    {
    public:
        [[nodiscard]] const char* GetModel() const;
    };
    struct BOUND_DATA
    {
        std::int16_t v[6];
    };

    class TESBoundObject : public TESForm
    {
    public:
        [[nodiscard]] const char* GetName() const;
        BOUND_DATA                boundData;
    };

    class TESDescription
    {
    public:
        void GetDescription(BSString& a_out, TESForm* a_parent, std::uint32_t a_fieldType = 'CSED');
    };

    struct OBJ_BOOK
    {
        enum class Flag { kNone = 0, kTeachesSpell = 1 << 2 };
        enum class Type { kBookTome = 0 };
        Flag flags;
        Type type;
    };

    class TESFile
    {
    public:
        [[nodiscard]] std::string_view GetFilename() const noexcept;
    };

    class BGSTextureSet : public TESBoundObject, public BSTextureSet
    {
    };
    class TESModelTextureSwap
    {
    public:
        struct AlternateTexture
        {
            BGSTextureSet* textureSet;
            std::uint32_t  index3D;
            std::uint32_t  unk0C;
            BSFixedString  name3D;
        };
        virtual void      CopyComponent(TESModelTextureSwap* a_rhs);
        AlternateTexture* alternateTextures;
        std::uint32_t     numAlternateTextures;
    };
    class TESObjectBOOK : public TESBoundObject, public TESDescription, public TESModelTextureSwap
    {
    public:
        static constexpr auto FORMTYPE = FormType::Book;
        void                  SetFullName(const char* a_name);
        [[nodiscard]] const char* GetFullName() const;
        [[nodiscard]] virtual const char* GetModel() const;
        [[nodiscard]] bool TeachesSpell() const;
        [[nodiscard]] bool TeachesSkill() const;
        [[nodiscard]] const char* GetName() const;
        [[nodiscard]] bool IsNoteScroll() const;
        virtual void              SetModel(const char* a_model);
        [[nodiscard]] virtual bool HasKeyword(const BGSKeyword* a_keyword) const;
        bool                      AddKeyword(BGSKeyword* a_keyword);
        void                      ForEachKeyword(const std::function<BSContainer::ForEachResult(BGSKeyword*)>& a_callback) const;
        OBJ_BOOK                  data;
        TESObjectSTAT*            inventoryModel;
        TESDescription            itemCardDescription;
        BGSSoundDescriptorForm*   pickupSound;
        BGSSoundDescriptorForm*   putdownSound;
        float                     weight;
        std::int32_t              value;
    };

    class IFormFactory
    {
    public:
        template <class T>
        static T* Create();
    };

    class BSExtraData
    {
    };
    class ExtraLinkedRef : public BSExtraData
    {
    public:
        struct LinkedRef
        {
            BGSKeyword*          keyword;
            class TESObjectREFR* refr;
        };
        BSTSmallArrayStub<LinkedRef> linkedRefs;
    };
    class ExtraDataList
    {
    public:
        template <class T>
        [[nodiscard]] const T* GetByType() const;
    };
    class InventoryEntryData
    {
    public:
        std::int32_t countDelta;
    };
    class TESObjectREFR : public TESForm
    {
    public:
        using InventoryItemMap = std::map<TESBoundObject*, std::pair<std::int32_t, std::unique_ptr<InventoryEntryData>>>;
        [[nodiscard]] TESBoundObject* GetBaseObject();
        [[nodiscard]] const TESBoundObject* GetBaseObject() const;
        [[nodiscard]] bool                  IsDisabled() const;
        void                                Disable();
        void                                Enable(bool a_resetInventory);
        virtual void AddObjectToContainer(TESBoundObject* a_object, ExtraDataList* a_extraList, std::int32_t a_count, TESObjectREFR* a_fromRefr);
        [[nodiscard]] InventoryItemMap GetInventory(std::function<bool(TESBoundObject&)> a_filter, bool a_noInit = false);
        using InventoryCountMap = std::map<TESBoundObject*, std::int32_t>;
        [[nodiscard]] InventoryCountMap GetInventoryCounts(std::function<bool(TESBoundObject&)> a_filter, bool a_noInit = false);
        template <class Reason>
        void RemoveItem(TESBoundObject* a_item, std::int32_t a_count, Reason a_reason, void* a_extraList, TESObjectREFR* a_moveToRef);
        [[nodiscard]] class BGSLocation*   GetCurrentLocation() const;
        [[nodiscard]] class TESObjectCELL* GetParentCell() const;
        [[nodiscard]] const char*          GetName() const;
        ExtraDataList                      extraList;
    };
    class BGSLocation : public TESForm
    {
    public:
        [[nodiscard]] const char* GetName() const;
        [[nodiscard]] bool        HasKeywordString(std::string_view a_editorID) const;
        BGSLocation*              parentLoc;
    };
    class TESObjectCELL : public TESForm
    {
    public:
        [[nodiscard]] const char*  GetName() const;
        void                       ForEachReference(std::function<BSContainer::ForEachResult(TESObjectREFR*)> a_callback) const;
        [[nodiscard]] BGSLocation* GetLocation() const;
        [[nodiscard]] TESForm*     GetOwner();
        [[nodiscard]] bool         IsInteriorCell() const;
    };
    class Calendar
    {
    public:
        static Calendar*            GetSingleton();
        [[nodiscard]] float         GetHour() const;
        [[nodiscard]] float         GetDay() const;
        [[nodiscard]] std::string   GetDayName() const;
        [[nodiscard]] std::string   GetMonthName() const;
    };
    struct MenuOpenCloseEvent
    {
        BSFixedString menuName;
        bool          opening;
    };

    enum class ITEM_REMOVE_REASON { kRemove = 0 };
    void PlaySound(const char* a_editorID);
    namespace SendHUDMessage
    {
        void ShowHUDMessage(const char* a_notification, const char* a_soundToPlay = nullptr, bool a_cancelIfAlreadyQueued = true);
        void ShowInventoryChangeMessage(TESBoundObject* a_object, std::int32_t a_count, bool a_added, bool a_playSound, const char* a_objectName = nullptr);
    }
    namespace SendUIMessage
    {
        void SendInventoryUpdateMessage(TESObjectREFR* a_inventoryRef, const TESBoundObject* a_updateObj);
    }
    class ObjectRefHandle
    {
    public:
        [[nodiscard]] NiPointer<TESObjectREFR> get() const;
    };
    enum class SIT_SLEEP_STATE : std::uint32_t { kNormal = 0, kIsSitting = 3 };
    class ActorState
    {
    public:
        [[nodiscard]] SIT_SLEEP_STATE GetSitSleepState() const noexcept;
    };
    class TESFurniture : public TESBoundObject
    {
    public:
        [[nodiscard]] bool HasKeywordString(std::string_view a_editorID) const;
    };
    class TESObjectANIO : public TESForm
    {
    public:
        [[nodiscard]] const char* GetModel() const;
    };
    template <class T>
    class BSTEventSource;
    template <class E>
    struct EnumSetStub
    {
        [[nodiscard]] E get() const;
    };
    struct BGSActorCellEvent
    {
        enum class CellFlag
        {
            kEnter = 0,
            kLeave = 1
        };
        FormID                cellID;
        EnumSetStub<CellFlag> flags;
    };
    class PlayerCharacter : public TESObjectREFR
    {
    public:
        static PlayerCharacter* GetSingleton();
        BSTEventSource<BGSActorCellEvent>* AsBGSActorCellEventSource() noexcept;
        [[nodiscard]] bool      IsInCombat() const;
        [[nodiscard]] NiAVObject* Get3D(bool a_firstPerson) const;
        bool                      GetGraphVariableBool(const BSFixedString& a_name, bool& a_out) const;
        bool                      SetGraphVariableInt(const BSFixedString& a_name, std::int32_t a_in);
        bool                      NotifyAnimationGraph(const BSFixedString& a_event);
        [[nodiscard]] ObjectRefHandle GetOccupiedFurniture() const;
        class ActorState*       AsActorState();
    };

    class TES
    {
    public:
        static TES* GetSingleton();
        void        ForEachReference(std::function<BSContainer::ForEachResult(TESObjectREFR*)> a_callback);
    };

    enum class UI_MESSAGE_TYPE : std::uint32_t
    {
        kUpdate,
        kShow,
        kReshow,
        kHide,
        kForceHide,
        kInventoryUpdate,
        kScaleformEvent,
        kUserEvent
    };

    enum class UI_MESSAGE_RESULTS : std::uint32_t
    {
        kHandled,
        kIgnore,
        kPassOn
    };

    template <class E>
    struct EnumSet
    {
        E operator*() const;
    };

    class IUIMessageData
    {
    public:
        virtual ~IUIMessageData() = default;
    };

    class BSUIMessageData : public IUIMessageData
    {
    public:
        BSFixedString fixedStr;
        static void   SendUIStringMessage(const BSFixedString& a_menuName, UI_MESSAGE_TYPE a_type, const BSFixedString& a_strData);
    };

    class UIMessage
    {
    public:
        BSFixedString            menu;
        EnumSet<UI_MESSAGE_TYPE> type;
        IUIMessageData*          data;
    };

    enum class UI_MENU_FLAGS : std::uint32_t
    {
        kNone = 0,
        kPausesGame = 1 << 0,
        kUsesCursor = 1 << 2
    };
    class IMenu
    {
    public:
        GPtr<GFxMovieView> uiMovie;
        struct Flags
        {
            void set(UI_MENU_FLAGS);
            void reset(UI_MENU_FLAGS);
        } menuFlags;
        [[nodiscard]] bool UsesCursor() const;
    };
    class CursorMenu
    {
    public:
        static constexpr std::string_view MENU_NAME = "Cursor Menu";
    };
    class InventoryEntryData;
    struct StandardItemData
    {
        InventoryEntryData* objDesc;
    };
    struct ItemList
    {
        struct Item
        {
            StandardItemData data;
        };
        void  Update();
        void  Update(TESObjectREFR* a_owner);
        Item* GetSelectedItem();
    };
    struct ItemCard
    {
        void     SetItem(const InventoryEntryData* a_item, bool a_ignoreStolen);
        GFxValue obj;
    };
    class InventoryMenu : public IMenu
    {
    public:
        static constexpr std::string_view MENU_NAME = "InventoryMenu";
        struct RUNTIME_DATA
        {
            ItemList* itemList;
            ItemCard* itemCard;
        };
        RUNTIME_DATA& GetRuntimeData();
        void          RefreshItemList();
    };
    class IAnimationGraphManagerHolder
    {
    public:
        virtual ~IAnimationGraphManagerHolder();
        virtual bool NotifyAnimationGraph(const BSFixedString& a_eventName);
        bool         GetGraphVariableBool(const BSFixedString& a_variableName, bool& a_out) const;
    };
    class SimpleAnimationGraphManagerHolder : public IAnimationGraphManagerHolder
    {
    };
    class BookMenu : public IMenu  // built with VR on: the animation graph base is left out
    {
    public:
        static constexpr std::string_view MENU_NAME = "Book Menu";
        struct RUNTIME_DATA
        {
            GPtr<GFxMovieView>    book;
            NiPointer<NiAVObject> bookModel;
            std::uint32_t         numRenderTargets;
            bool                  closeMenu;
            bool                  isNote;
            NiSourceTexture*      pageTexture;
            NiPointer<BSGeometry> pageTextGeo;
        };
        RUNTIME_DATA&         GetRuntimeData();
        static TESObjectBOOK* GetTargetForm();
    };
    inline constexpr std::array<REL::VariantID, 1> VTABLE_BookMenu{ REL::VariantID(0, 0, 0) };

    class Console
    {
    public:
        static constexpr std::string_view MENU_NAME = "Console";
    };

    class UI
    {
    public:
        static UI* GetSingleton();
        template <class T>
        GPtr<T> GetMenu();
        bool    IsMenuOpen(std::string_view a_menuName) const;
        template <class T>
        void AddEventSink(BSTEventSink<T>* a_sink);
        std::vector<GPtr<IMenu>> menuStack;
        using Create_t = IMenu*();
        struct UIMenuEntry
        {
            GPtr<IMenu> menu;
            Create_t*   create;
        };
        std::map<BSFixedString, UIMenuEntry> menuMap;
    };

    class UIMessageQueue
    {
    public:
        static UIMessageQueue* GetSingleton();
        void                   AddMessage(const BSFixedString& a_menu, UI_MESSAGE_TYPE a_type, IUIMessageData* a_data);
    };

    class ControlMap
    {
    public:
        static ControlMap* GetSingleton();
        void               AllowTextInput(bool a_allow);
    };

    class UserEvents
    {
    public:
        static UserEvents* GetSingleton();
        BSFixedString      accept;
        BSFixedString      cancel;
        BSFixedString      prevPage;
        BSFixedString      nextPage;
        BSFixedString      leftEquip;
        BSFixedString      rightEquip;
    };

    // ---------------------------------------------------------------- input
    enum class INPUT_DEVICE : std::uint32_t
    {
        kKeyboard,
        kMouse,
        kGamepad
    };

    class CharEvent;
    class ButtonEvent;

    enum class INPUT_EVENT_TYPE : std::uint32_t
    {
        kButton = 0,
        kMouseMove,
        kChar
    };

    class InputEvent
    {
    public:
        [[nodiscard]] INPUT_EVENT_TYPE GetEventType() const;
        [[nodiscard]] INPUT_DEVICE GetDevice() const;
        CharEvent*                 AsCharEvent();
        const CharEvent*           AsCharEvent() const;
        class MouseMoveEvent*       AsMouseMoveEvent();
        const class MouseMoveEvent* AsMouseMoveEvent() const;
        ButtonEvent*               AsButtonEvent();
        const ButtonEvent*         AsButtonEvent() const;
        InputEvent*                next;
    };

    class MouseMoveEvent : public InputEvent
    {
    public:
        std::int32_t mouseInputX;
        std::int32_t mouseInputY;
    };

    class CharEvent : public InputEvent
    {
    public:
        std::uint32_t keyCode;
    };

    class ButtonEvent : public InputEvent
    {
    public:
        [[nodiscard]] std::uint32_t GetIDCode() const;
        [[nodiscard]] bool          IsDown() const;
        [[nodiscard]] bool          IsHeld() const;
        [[nodiscard]] bool          IsUp() const;
        [[nodiscard]] float         HeldDuration() const;
    };

    enum class BSEventNotifyControl : std::uint32_t
    {
        kContinue,
        kStop
    };

    template <class T>
    class BSTEventSource
    {
    public:
        void SendEvent(const T* a_event);
        void AddEventSink(class BSTEventSink<T>* a_sink);
    };

    template <class T>
    class BSTEventSink
    {
    public:
        virtual ~BSTEventSink() = default;
        virtual BSEventNotifyControl ProcessEvent(const T* a_event, BSTEventSource<T>* a_source) = 0;
    };

    class BSWin32KeyboardDevice
    {
    public:
        [[nodiscard]] bool IsPressed(std::uint32_t a_keyCode) const;
    };

    class BSInputDeviceManager
    {
    public:
        static BSInputDeviceManager* GetSingleton();
        BSWin32KeyboardDevice*       GetKeyboard();
        template <class T>
        void AddEventSink(BSTEventSink<T>* a_sink);
    };

    template <class T>
    class BSTArray : public std::vector<T>
    {
    };

    class TESDataHandler
    {
    public:
        static TESDataHandler* GetSingleton();
        template <class T>
        BSTArray<T*>& GetFormArray();
        template <class T>
        T* LookupForm(FormID a_localFormID, std::string_view a_modName);
    };

    struct TESCellFullyLoadedEvent
    {
        TESObjectCELL* cell;
    };
    class ScriptEventSourceHolder
    {
    public:
        static ScriptEventSourceHolder* GetSingleton();
        template <class T>
        void AddEventSink(BSTEventSink<T>* a_sink);
    };

    template <class T>
    class BSTSmartPointer
    {
    public:
        T*       get() const;
        void     reset(T* a_ptr = nullptr);
        explicit operator bool() const;
    };
    using VMHandle = std::uint64_t;
    namespace BSScript
    {
        class Object
        {
        };
        class IFunctionArguments
        {
        };
        class Variable
        {
        };
        class IStackCallbackFunctor
        {
        public:
            virtual ~IStackCallbackFunctor() = default;
            virtual void operator()(Variable a_result) = 0;
            virtual void SetObject(const BSTSmartPointer<Object>& a_object) = 0;
        };
        class IObjectHandlePolicy
        {
        public:
            [[nodiscard]] virtual VMHandle EmptyHandle() const = 0;
            VMHandle                       GetHandleForObject(FormType a_typeID, const TESForm* a_srcData);
        };
        namespace Internal
        {
            class VirtualMachine
            {
            public:
                static VirtualMachine* GetSingleton();
                IObjectHandlePolicy*   GetObjectHandlePolicy();
                bool FindBoundObject(VMHandle a_handle, const char* a_className, BSTSmartPointer<Object>& a_result) const;
                bool DispatchMethodCall(VMHandle a_handle, const BSFixedString& a_className, const BSFixedString& a_fnName, IFunctionArguments* a_args,
                    BSTSmartPointer<IStackCallbackFunctor>& a_result);
            };
        }
    }
    template <class... Args>
    BSScript::IFunctionArguments* MakeFunctionArguments(Args&&... a_args);

    class TESGlobal : public TESForm
    {
    public:
        float value;
    };
}
