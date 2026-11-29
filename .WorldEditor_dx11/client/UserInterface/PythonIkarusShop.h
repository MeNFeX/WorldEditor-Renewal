#ifndef __INCLUDE_HEADER_PYTHON_OFFLINESHO__
#define __INCLUDE_HEADER_PYTHON_OFFLINESHO__

#ifdef ENABLE_IKASHOP_RENEWAL
#include <optional>
#include <array>
#include <algorithm>
#include <cstddef>
#include <deque>
#include <unordered_set>
// #include <ranges>
#include "PythonBackground.h"
#include "Packet.h"
#include "StdAfx.h"
namespace ikashop
{
	template <class T ,template <class> class S, typename S<T>::iterator >
	void ForEach(S<T>& container, std::function<void(T&)> func){
		std::for_each(container.begin(), container.end(), func);
	}

	template <class T , class K, template <class,class> class S, typename S<K,T>::iterator >
	void ForEach(S<K,T>& container, std::function<void(T&)> func){
		std::for_each(container.begin(), container.end(), [&](auto&& iter){ func(iter.second); });
	}

	template <class T>
	void DeletePointersContainer(T& obj) {
		ForEach(obj, [](auto&& iter){ delete(iter); });
	}

	enum eConstOfflineshop {
		OFFLINESHOP_DURATION_MAX_DAYS	= 8,
		OFFLINESHOP_DURATION_MAX_HOURS	= 23,
		OFFLINESHOP_DURATION_MAX_MINUTES = OFFLINESHOP_DURATION_MAX_DAYS * 24 * 60,
		OFFLINESHOP_MAX_FILTER_HISTORY_SIZE = 25,
#ifdef USE_IKASHOP_UI_RENEWED
		OFFLINESHOP_GRID_WIDTH = 10,
		OFFLINESHOP_GRID_HEIGHT = 8,
#else
		OFFLINESHOP_GRID_WIDTH = 15,
		OFFLINESHOP_GRID_HEIGHT = 10,
#endif
		OFFLINESHOP_GRID_CELL_COUNT = OFFLINESHOP_GRID_WIDTH * OFFLINESHOP_GRID_HEIGHT,

#ifdef EXTEND_IKASHOP_ULTIMATE
		OFFLINESHOP_PAGE_COUNT = 3,
		OFFLINESHOP_PAGE_SIZE = OFFLINESHOP_GRID_WIDTH * OFFLINESHOP_GRID_HEIGHT,
		OFFLINESHOP_MAX_ITEMS_PER_SHOP = OFFLINESHOP_PAGE_COUNT * OFFLINESHOP_PAGE_SIZE,
#else
		OFFLINESHOP_MAX_ITEMS_PER_SHOP = OFFLINESHOP_GRID_CELL_COUNT,
#endif

#ifdef USE_OFFLINESHOP_SEARCH_V2
		OFFLINESHOP_MAX_SEARCH_RESULT = 100,
#else
		OFFLINESHOP_MAX_SEARCH_RESULT = 2500,
#endif
		OFFLINESHOP_MAX_PENDING_OFFERS = 30,
		OFFLINESHOP_MAX_OFFER_LIST = 500,
		OFFLINESHOP_MAX_SAFEBOX_SIZE = 100,
		// Hard cap — 1000 Granny + ThinBoard instances heap-corrupt under load.
		OFFLINESHOP_MAX_VISIBLE_ENTITIES = 2000,
		OFFLINESHOP_MAX_NOTIFICATIONS = 100,
		OFFLINESHOP_MAX_AUCTION_LIST = 500,

		SAFEBOX_GRID_WIDTH = 9,
		SAFEBOX_GRID_HEIGHT = 11,
		SAFEBOX_PAGE_COUNT = 3,
	};

	template<int WIDTH, int HEIGHT>
	class CShopGrid
	{
		static constexpr auto CELL_COUNT = WIDTH * HEIGHT;

	public:
		void Clear()
		{
			m_cells = {};
		}

		void RegisterItem(int cell, int size)
		{
			const auto [col, row] = _DecomposeCell(cell);
			for (int i = 0; i < size; i++)
				_SetCellState(_ComposeCell(col, row + i), true);
		}

		void UnregisterItem(int cell, int size)
		{
			const auto [col, row] = _DecomposeCell(cell);
			for (int i = 0; i < size; i++)
				_SetCellState(_ComposeCell(col, row + i), false);
		}

		bool CheckSpace(int cell, int size)
		{
			const auto [col, row] = _DecomposeCell(cell);
			for (int crow = row; crow < row + size; crow++)
				if (_GetCellState(_ComposeCell(col, crow)))
					return false;
			return true;
		}

		std::optional<int> FindSpace(int size)
		{
			for (int cell = 0; cell < CELL_COUNT; cell++)
				if (CheckSpace(cell, size))
					return cell;
			return std::nullopt;
		}

		constexpr int GetCellCount() {
			return WIDTH * HEIGHT;
		}

	private:
		std::pair<int, int> _DecomposeCell(int cell) { return { cell % WIDTH, cell / WIDTH }; }
		int _ComposeCell(int col, int row) { return row * WIDTH + col; }
		void _SetCellState(int cell, bool state) { if (cell >= 0 && cell < CELL_COUNT) m_cells[cell] = state; }
		bool _GetCellState(int cell) { return cell >= 0 && cell < CELL_COUNT ? m_cells[cell] : true; }

	private:
		std::array<bool, WIDTH*HEIGHT> m_cells{};
	};


	DWORD GetItemHash(const TShopPlayerItem& item);

	namespace python 
	{
		struct PythonReference
		{
		public:
			static PythonReference steal(PyObject* obj){
				PythonReference ref;
				ref.m_obj = obj;
				return ref;
			}

		private:
			PythonReference() = default;
		
		public:
			PythonReference(PyObject* obj) : m_obj{ obj } { Py_XINCREF(obj); }
			PythonReference(const PythonReference& r) : m_obj{ r.m_obj } { Py_XINCREF(r.m_obj); }
			PythonReference(PythonReference&& r) : m_obj{ r.m_obj } { r.m_obj = nullptr; }
			~PythonReference() { Py_XDECREF(m_obj); }

			operator PyObject* () { return m_obj; }
			PyObject* weakRef() const { return m_obj; }

			operator bool() const { return m_obj != nullptr && m_obj != Py_None && PyObject_IsTrue(m_obj); }

		private:
			PyObject* m_obj = nullptr;
		};

		struct PythonGarbageCollector
		{
			// integer values
			PyObject* makeInteger(int val) { return _Register(PyInt_FromLong(static_cast<long>(val))); }
			PyObject* makeInteger(long val) { return _Register(PyInt_FromLong(val)); }
			PyObject* makeInteger(DWORD val) { return _Register(PyInt_FromSize_t(val)); }
			PyObject* makeInteger(int64_t val) { return _Register(PyLong_FromLongLong(val)); }
			PyObject* makeInteger(uint64_t val) { return _Register(PyLong_FromUnsignedLongLong(val)); }
			// floating values
			PyObject* makeFloat(float value) { return _Register(PyFloat_FromDouble(static_cast<double>(value))); }
			PyObject* makeFloat(double value) { return _Register(PyFloat_FromDouble(value)); }
			// boolean
			PyObject* makeBool(bool value) { return _Register(PyBool_FromLong(value ? 1 : 0)); }
			// string
			PyObject* makeString(const std::string& str) { return _Register(PyString_FromString(str.c_str())); }
			PyObject* makeString(const char* str) { return _Register(PyString_FromString(str)); }
			// objects
			PyObject* makeDict() { return _Register(PyDict_New()); }
			PyObject* makeList(size_t count = 0) { return _Register(PyList_New(count)); }
			PyObject* makeTuple(size_t count = 0) { return _Register(PyTuple_New(count)); }
			
			template<class ...Args>
			PyObject* makeValue(const std::string& str, const Args& ...arg) {
				return _Register(Py_BuildValue(str.c_str(), arg...));
			}

			PyObject* registerObject(PyObject* obj){ objects.emplace_back(obj); return obj; }

			~PythonGarbageCollector(){ std::for_each(objects.begin(), objects.end(), [](auto&& obj) { Py_XDECREF(obj); }); }

		private:
			PyObject* _Register(PyObject* ptr) { objects.emplace_back(ptr); return ptr; }

		private:
			std::vector<PyObject*> objects;
		};

		struct PythonSafeDict;
		struct PythonSafeList;

		template<class Type>
		constexpr bool IsPythonSafeType = std::is_same_v<Type, PythonSafeDict> || std::is_same_v<Type, PythonSafeList> || std::is_same_v<Type, PythonReference>;

		struct PythonSafeDict
		{
			PythonSafeDict() { dict = collector.makeDict(); }
			PythonSafeDict(const PythonSafeDict& r) { dict = collector.registerObject(r.incRef()); }

			// integers
			void set(const std::string& key, bool value) { PyDict_SetItemString(dict, key.c_str(), collector.makeBool(value)); }
			void set(const std::string& key, int value) { PyDict_SetItemString(dict, key.c_str(), collector.makeInteger(value)); }
			void set(const std::string& key, long value) { PyDict_SetItemString(dict, key.c_str(), collector.makeInteger(value)); }
			void set(const std::string& key, DWORD value) { PyDict_SetItemString(dict, key.c_str(), collector.makeInteger(value)); }
			void set(const std::string& key, int64_t value) { PyDict_SetItemString(dict, key.c_str(), collector.makeInteger(value)); }
			void set(const std::string& key, uint64_t value) { PyDict_SetItemString(dict, key.c_str(), collector.makeInteger(value)); }
			// floats
			void set(const std::string& key, float value) { PyDict_SetItemString(dict, key.c_str(), collector.makeFloat(value)); }
			void set(const std::string& key, double value) { PyDict_SetItemString(dict, key.c_str(), collector.makeFloat(value)); }
			// strings
			void set(const std::string& key, const std::string& value) { PyDict_SetItemString(dict, key.c_str(), collector.makeString(value)); }
			void set(const std::string& key, const char* value) { PyDict_SetItemString(dict, key.c_str(), collector.makeString(value)); }
			// objects
			void set(const std::string& key, PyObject* obj) { PyDict_SetItemString(dict, key.c_str(), obj); }

			template<typename Type, std::enable_if_t<IsPythonSafeType<Type>, int> = 0>
			void set(const std::string& key, const Type& value) { PyDict_SetItemString(dict, key.c_str(), value.weakRef()); }

			// references
			PyObject* weakRef() const { return dict; }
			PythonReference ref() const { return { dict }; }
			PyObject* incRef() const { Py_XINCREF(dict); return dict; }

		private:
			PyObject* dict = nullptr;
			PythonGarbageCollector collector;
		};

		struct PythonSafeList
		{
			PythonSafeList() { list = collector.makeList(); }
			PythonSafeList(const PythonSafeList& r) { list = collector.registerObject(r.incRef()); }

			// integers
			void append(bool value) { PyList_Append(list, collector.makeBool(value)); }
			void append(int value) { PyList_Append(list, collector.makeInteger(value)); }
			void append(long value) { PyList_Append(list, collector.makeInteger(value)); }
			void append(DWORD value) { PyList_Append(list, collector.makeInteger(value)); }
			void append(int64_t value) { PyList_Append(list, collector.makeInteger(value)); }
			void append(uint64_t value) { PyList_Append(list, collector.makeInteger(value)); }
			// floats
			void append(float value) { PyList_Append(list, collector.makeFloat(value)); }
			void append(double value) { PyList_Append(list, collector.makeFloat(value)); }
			// strings
			void append(const std::string& value) { PyList_Append(list, collector.makeString(value)); }
			void append(const char* value) { PyList_Append(list, collector.makeString(value)); }
			// objects
			void append(PyObject* obj) { PyList_Append(list, obj); }

			template<typename Type, std::enable_if_t<IsPythonSafeType<Type>, int> = 0>
			void append(const Type& value) { PyList_Append(list, value.weakRef()); }

			// references
			PyObject* weakRef() const { return list; }
			PythonReference ref() const { return { list }; }
			PyObject* incRef() const { Py_XINCREF(list); return list; }

		private:
			PyObject* list = nullptr;
			PythonGarbageCollector collector;
		};

		template<class Type>
		inline PythonSafeDict ExtractPythonDictPlayerItem(const Type& info) {
			// appending item attributes
			PythonGarbageCollector collector;
			PythonSafeList attrList;
			for (int j = 0; j < ITEM_ATTRIBUTE_SLOT_MAX_NUM; j++)
				attrList.append(collector.makeValue("(ii)", info.aAttr[j].bType, info.aAttr[j].sValue));

			// appending item sockets
			PythonSafeList socketList;
			for (int j = 0; j < ITEM_SOCKET_SLOT_MAX_NUM; j++)
				socketList.append(info.alSockets[j]);

			// making item dict
			PythonSafeDict itemDict;
			itemDict.set("id", info.id);
			itemDict.set("owner", info.owner);
			itemDict.set("vnum", info.vnum);
			itemDict.set("count", info.count);
#ifdef ENABLE_COLOR_SLOT_ITEM
			itemDict.set("color", info.dwBorderColor);
#endif
#ifdef ENABLE_CHANGELOOK_SYSTEM
			itemDict.set("look", info.id);
#endif
#ifdef ENABLE_NEW_NAME_ITEM
			itemDict.set("varname", info.name);
#endif
			itemDict.set("attrs", attrList.weakRef());
			itemDict.set("sockets", socketList.weakRef());
			itemDict.set("window", info.window);
			itemDict.set("cell", info.pos);
#ifdef EXTEND_IKASHOP_PRO
			itemDict.set("hash", GetItemHash(info));
#endif
			return itemDict;
		}

		template<class Type>
		inline PythonSafeDict ExtractPythonDictShopItem(const Type& info) {
			auto itemDict = ExtractPythonDictPlayerItem(info);
			itemDict.set("price", info.price.yang);
#ifdef ENABLE_CHEQUE_SYSTEM
			itemDict.set("cheque", info.price.cheque);
#endif
			return itemDict;
		}

#ifdef EXTEND_IKASHOP_ULTIMATE
		template<class Type>
		inline PythonSafeDict ExtractPythonDictShopItemView(const Type& info) {
			auto itemDict = ExtractPythonDictShopItem(info);
			itemDict.set("priceavg", info.priceavg);
			return itemDict;
		}
#endif

#ifdef EXTEND_IKASHOP_PRO
		inline PythonSafeDict ExtractPythonDictNotification(const ikashop::TNotificationInfo& info) {
			PythonSafeDict dict;
			dict.set("id", info.id);
			dict.set("type", (int)info.type);
			dict.set("who", info.who);
			dict.set("what", info.what);
			dict.set("format", info.format);
			dict.set("datetime", info.datetime);
			dict.set("seen", info.seenflag);
			return dict;
		};
#endif

		template<class ContainerType, class FuncType>
		inline PythonSafeList ExtractPythonListFromContainer(const ContainerType& container, FuncType func) {
			PythonSafeList list;
			for(auto& element : container)
				list.append(func(element));
			return list;
		}

		template<class ContainerType>
		inline PythonSafeList ExtractPythonPlayerItemList(const ContainerType& container) {
			static auto func = [](auto&& value) { return ExtractPythonDictPlayerItem(value); };
			return ExtractPythonListFromContainer(container, func);
		}

		template<class ContainerType>
		inline PythonSafeList ExtractPythonShopItemList(const ContainerType& container) {
			static auto func = [](auto&& value) { return ExtractPythonDictShopItem(value); };
			return ExtractPythonListFromContainer(container, func);
		}

#ifdef EXTEND_IKASHOP_ULTIMATE
		template<class ContainerType>
		inline PythonSafeList ExtractPythonShopItemViewList(const ContainerType& container) {
			static auto func = [](auto&& value) { return ExtractPythonDictShopItemView(value); };
			return ExtractPythonListFromContainer(container, func);
		}
#endif
	}
}

#ifdef ENABLE_IKASHOP_ENTITIES
namespace ikashop
{
	class ShopInstance {
		using SkinType = int;
		using ShopID = uint32_t;
		using SignString = std::string;
#ifdef EXTEND_IKASHOP_ULTIMATE
		using EffectID = DWORD;
		using EffectFile = std::string;
		using BoneIndex = int;
	private:
		static DWORD _FindEffectCRC(const EffectFile& name);
		static inline std::map<EffectFile, EffectID> s_RegisterEffectMap;
	public:
		static void LoadShopSkinSettings();
	private:
		struct SkinEffectInfo 
		{
			std::string script{};
			std::string bone{};
			Vector3 position{};
			Vector3 rotation{};
		};

		struct SkinInfo
		{
			std::vector<SkinEffectInfo> effects;
			std::string folder;
			std::string model;
		};

		static inline std::map<int, SkinInfo> s_SkinMap;
		static void _LoadShopSkin(int index, const std::string& folder, const std::string& msm);
#endif

	public:
		ShopInstance(SkinType Skin);

		void SetVID(ShopID dwVID) {
			m_VirtualID = dwVID;
		}
		ShopID GetVID() const {
			return m_VirtualID;
		}
		void SetShopType(SkinType iType) {
			m_Skin = iType;
		}
		SkinType GetType() const {
			return m_Skin;
		}
		bool IsSkin() const {
			return m_Skin != 0;
		}
		CGraphicThingInstance* GetThingInstancePtr() {
			return &m_GraphicThing;
		}
		const CGraphicThingInstance* GetThingInstancePtr() const {
			return &m_GraphicThing;
		}
		float GetTitleAnchorHeight() const;

		void SetName(const SignString& str);
		const SignString& GetName();
		void Show(float x, float y, float z);
		void Clear();
		void Render();
		void RenderText();
		void BlendRender();
		void Update();

		bool IsPickable();
		bool IsPicked();

		void HideAllEffects();
		void ShowAllEffects();
#ifdef EXTEND_IKASHOP_ULTIMATE
		void DetachEffects();
		void AttachSkinEffects();
		bool HasAttachedEffects() const { return !m_AttachedEffect.empty(); }
#endif

	private:
		CGraphicThingInstance m_GraphicThing{};
		CGraphicTextInstance m_Text;
		float m_TextHeight;
		ShopID m_VirtualID = 0;
		SkinType m_Skin = 0;
		bool m_shownEffects = true;
#ifdef EXTEND_IKASHOP_ULTIMATE
		struct AttachedEffectInfo {
			EffectID id;
			BoneIndex bone;
			Vector3 position;
			Vector3 rotation;
		};

		std::vector<AttachedEffectInfo> m_AttachedEffect{};
		void _PinEffectMatrices();
#endif
	};
}
#endif


class CPythonIkarusShop : public CSingleton<CPythonIkarusShop>
{

public:
	struct TFilterHistoryElement : public ikashop::TFilterInfo
	{
		int64_t	datetime;
		DWORD count;

		bool operator<(const TFilterHistoryElement& right)  const{
			return datetime < right.datetime;
		}

		bool operator>(const TFilterHistoryElement& right) const {
			return datetime > right.datetime;
		}

		bool operator==(const TFilterHistoryElement& right) const {
			return datetime == right.datetime;
		}

		bool operator!=(const TFilterHistoryElement& right) const {
			return datetime != right.datetime;
		}
	};


	typedef std::vector<TFilterHistoryElement> FILTERHISTORY;
	typedef FILTERHISTORY::iterator FILTERHISTORY_ITER;

	static void NowDatetime(int64_t& datetime)
	{
		datetime = static_cast<int64_t>(std::time(nullptr));
	}

	static constexpr auto PRICE_HISTORY_EXPIRATION = 7 * 24 * 60 * 60;
	static constexpr auto NOTIFICATION_EXPIRATION = 10 * 24 * 60 * 60;
#ifdef EXTEND_IKASHOP_ULTIMATE
#ifdef USE_IKASHOP_UI_RENEWED
	static constexpr auto OFFSHOP_LOCK_INDEX_INIT = (10 * 8) * 2;
#else
	static constexpr auto OFFSHOP_LOCK_INDEX_INIT = 15 * 10; // first page unlocked by default
#endif
#endif

#ifdef EXTEND_IKASHOP_PRO
	struct PriceHistoryElement 
	{
		int64_t expiration;
		int64_t price;
		DWORD count = 1;
#ifdef ENABLE_CHEQUE_SYSTEM
		int cheque = 0;
#endif
	};
#endif

public:
	CPythonIkarusShop();
	~CPythonIkarusShop();

	//starts
	void SetSearchShopBoard(PyObject* poWindow);
	PyObject* GetSearchShopBoard();
	void SetBusinessBoard(PyObject* poWindow);
	PyObject* GetBusinessBoard();

#ifdef EXTEND_IKASHOP_ULTIMATE
	void SetShopSkinBoard(PyObject* poWindow);
	PyObject* GetShopSkinBoard();
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
	void OpenShop(const ikashop::TShopInfo& shop, const std::vector<ikashop::TShopItemView>& vec);
	void OpenShopOwner(const ikashop::TShopInfo& shop, const std::vector<ikashop::TShopItemView>& vec
#ifdef USE_IKASHOP_UI_RENEWED
, const ikashop::TValutesInfo& valute
#endif
	);
#else
	void OpenShop(const ikashop::TShopInfo& shop, const std::vector<ikashop::TShopItem>& vec);
	void OpenShopOwner(const ikashop::TShopInfo& shop, const std::vector<ikashop::TShopItem>& vec
#ifdef USE_IKASHOP_UI_RENEWED
, const ikashop::TValutesInfo& valute
#endif
	);
#endif
	void OpenShopOwnerNoShop(
#ifdef USE_IKASHOP_UI_RENEWED
const ikashop::TValutesInfo& valute
#endif
	);

	void ShopClose();
	void ShopExpiredGuesting(DWORD ownerid);
	void ShopRemoveItem(bool owner, DWORD itemid);

	void ShopGuestEditItem(DWORD itemid, const ikashop::TPriceInfo& price);
	void ShopOwnerEditItem(DWORD itemid, const ikashop::TPriceInfo& price);


	void ShopFilterResult(const std::vector<ikashop::TSearchResultInfo>& vec);
	void OfferListReceived(const std::vector<ikashop::TOfferListElement>& offers);

	void SafeboxRefresh(const ikashop::TValutesInfo& valute, const std::vector<ikashop::TShopPlayerItem>& item);
#ifdef USE_IKASHOP_UI_RENEWED
	void SafeboxRefreshValutes(const ikashop::TValutesInfo& valute);
#endif
	void SafeboxRemoveItem(DWORD itemid);
	void SafeboxAddItem(const ikashop::TShopPlayerItem& item);

	void AuctionList(const std::vector<ikashop::TAuctionListElement>& auctions);
#ifdef EXTEND_IKASHOP_ULTIMATE
	void MyAuctionOpen(const ikashop::TAuctionInfo& auction, const std::vector<ikashop::TAuctionOfferInfo>& offers, long long priceavg);
	void AuctionOpen(const ikashop::TAuctionInfo& auction, const std::vector<ikashop::TAuctionOfferInfo>& offers, long long priceavg);
#else
	void MyAuctionOpen(const ikashop::TAuctionInfo& auction, const std::vector<ikashop::TAuctionOfferInfo>& offers);
	void AuctionOpen(const ikashop::TAuctionInfo& auction, const std::vector<ikashop::TAuctionOfferInfo>& offers);
#endif
	void OpenMyAuctionNoAuction();

	//filter caching
	void LoadFilterHistory();
	void SaveFilterHistory();
	void AddNewFilterToHistory(TFilterHistoryElement& element);
	void PopOldestFilterHistoryElement();

#ifdef EXTEND_IKASHOP_PRO
	// price caching
	void LoadPriceHistory();
	void SavePriceHistory();
	void RegisterPriceHistory(DWORD vnum, DWORD count, DWORD hash, const ikashop::TPriceInfo& price);
	std::optional<ikashop::TPriceInfo> GetPriceHistory(DWORD vnum, DWORD hash, DWORD count);
#endif

	//interfaces methods
	ikashop::python::PythonSafeList GetFilterHistory();
	std::vector<std::string> GetItemNames();

	//create shop methods
	void ShopBuilding_AddItem(int win, int slot);
	void AuctionBuilding_AddItem(int win, int slot);

#ifdef EXTEND_IKASHOP_PRO
	void RefreshBoardCounters(int safebox, int auction, int offers, int notifications);
#else
	void RefreshBoardCounters(int safebox, int auction, int offers);
#endif

#ifdef EXTEND_IKASHOP_PRO
	void RegisterNotification(const ikashop::TNotificationInfo& info);
	void PushNotification(const ikashop::TNotificationInfo& info);
	void LoadNotifications();
	void SaveNotifications();
	const std::deque<ikashop::TNotificationInfo>& GetNotifications();
	void SetNotificationList(const std::vector<ikashop::TNotificationInfo>& notifications);
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
	void PriceAverageResponse(long long average);
#endif

#ifdef ENABLE_IKASHOP_ENTITIES
	void InsertEntity(DWORD vid , int type, const char* name, long x, long y, long z);
	void RemoveEntity(DWORD vid);
	// fHeight <= 0 → auto from model top (like character TextTail). pDist optional.
	bool GetEntityProjectPosition(DWORD vid, float fHeight, float* pfx, float* pfy, float* pDist = nullptr) const;

	void RenderEntities();
	void UpdateEntities();

	bool GetShowNameFlag();
	void SetShowNameFlag(bool flag);

	void DeleteEntities();
	bool CheckPickedShopEntity(DWORD* ret);

	// Pixel positions for mini-map / radar (x,y game space, same as CharacterManager).
	void CollectMiniMapPositions(std::vector<std::pair<float, float>>& out, size_t maxCount) const;
#endif

	void PopupMessage(const std::string& message);
	void DeleteSearchResult(DWORD itemid);
	void RemoveShopSearchItems(const std::vector<DWORD>& itemids);

private:
#ifdef ENABLE_IKASHOP_ENTITIES
	void FlushPendingEntityRemoves(size_t maxRemoves = 4);
	void SyncNearbyTitleBoards();
#endif
	bool CallOnBusinessBoard(const std::string& func, PyObject* args = nullptr);
	bool CallOnSearchShopBoard(const std::string& func, PyObject* args = nullptr);

private:
	PyObject* m_businessBoard = nullptr;
	PyObject* m_searchShopBoard = nullptr;
#ifdef EXTEND_IKASHOP_ULTIMATE
	PyObject* m_shopSkinBoard = nullptr;
#endif

	FILTERHISTORY m_filterHistory;

	// price history
#ifdef EXTEND_IKASHOP_PRO
	std::map<DWORD, PriceHistoryElement> m_priceByVnum;
	std::map<DWORD, PriceHistoryElement> m_priceByHash;
#endif

#ifdef ENABLE_IKASHOP_ENTITIES
	std::vector<std::unique_ptr<ikashop::ShopInstance>> m_shopInstances;
	std::deque<DWORD> m_pendingEntityRemoves;
	bool m_bIsShowName;
#endif

#ifdef EXTEND_IKASHOP_PRO
	std::deque<ikashop::TNotificationInfo> m_notifications;
#endif

#ifdef USE_OFFLINESHOP_SEARCH_V2
private:
#ifdef USE_PREMIUM_AFFECT
	bool m_bAscendingPrices;
#endif
    std::vector<ikashop::TSearchResultInfo> m_vecShopSearchItem;
    int32_t m_iShopSearchCurrPage, m_iShopSearchMaxxPage;
    std::unordered_set<DWORD> m_setShopSearchHiddenIds;

    void HideShopSearchItem(DWORD itemid);
    void FilterShopSearchHiddenItems(std::vector<ikashop::TSearchResultInfo>& items);

public:
#ifdef USE_PREMIUM_AFFECT
	bool ChangeAscendingOrder(const bool bFlag);
#endif

    void ClearShopSearchItem();
    void ClearShopSearchHiddenIds();

    void SetShopSearchItemPageData(const int32_t curr, const int32_t maxx);
    int32_t GetShopSearchPageCurr() const;
    int32_t GetShopSearchPageMaxx() const;

    size_t GetShopSearchItemCount() const;
    bool GetShopSearchItemData(uint32_t index, const ikashop::TSearchResultInfo** c_pItemData);
#endif
};


extern void initikashop();



#endif

#endif //__INCLUDE_HEADER_PYTHON_OFFLINESHO__