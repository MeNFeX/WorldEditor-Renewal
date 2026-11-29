#pragma once

#include "AbstractCharacterManager.h"
#include <unordered_map>
#include "InstanceBase.h"
#include "../GameLib/PhysicsObject.h"

class CPythonCharacterManager : public CSingleton<CPythonCharacterManager>, public IAbstractCharacterManager, public IObjectManager
{
	public:
		// Character List
		typedef std::list<CInstanceBase *>			TCharacterInstanceList;
		typedef std::map<DWORD, CInstanceBase *>	TCharacterInstanceMap;

		class CharacterIterator;

	public:
		CPythonCharacterManager();
		virtual ~CPythonCharacterManager();

		virtual void AdjustCollisionWithOtherObjects(CActorInstance* pInst );

		void EnableSortRendering(bool isEnable);

		bool IsRegisteredVID(DWORD dwVID);
		bool IsAliveVID(DWORD dwVID);
		bool IsDeadVID(DWORD dwVID);
		bool IsCacheMode();

#ifdef ENABLE_ULTIMATE_REGEN
		void GetMobWithVnum(DWORD bossVnum, std::vector<CInstanceBase*>& m_Data);
#endif

		bool OLD_GetPickedInstanceVID(DWORD* pdwPickedActorID);
		CInstanceBase* OLD_GetPickedInstancePtr();
		Vector2& OLD_GetPickedInstPosReference();

		CInstanceBase* FindClickableInstancePtr();

#ifdef __AUTO_HUNT__
		CInstanceBase* FindVictim(CInstanceBase* pkInstMain, float fMaxDistance, TPixelPosition* startPoint, const bool m_bAutoHuntMob, const bool m_bAutoHuntStone, DWORD dwSkipVID = 0);
		bool CanAttackToTarget(CInstanceBase* pkInstMain, CInstanceBase* pkInstInstance);
#endif

		void InsertPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst);
		void RemovePVPKey(DWORD dwVIDSrc, DWORD dwVIDDst);
		void ChangeGVG(DWORD dwSrcGuildID, DWORD dwDstGuildID);

		void GetInfo(std::string* pstInfo);

		void ClearMainInstance();
		bool SetMainInstance(DWORD dwVID);
		CInstanceBase* GetMainInstancePtr();

		void								SCRIPT_SetAffect(DWORD dwVID, DWORD eAffect, BOOL isVisible);
		void								SetEmoticon(DWORD dwVID, DWORD eEmoticon);
		bool								IsPossibleEmoticon(DWORD dwVID);
		void								ShowPointEffect(DWORD dwVID, DWORD ePoint);
		bool								RegisterPointEffect(DWORD ePoint, const char* c_szFileName);

		// System
		void								Destroy();

		void								DeleteAllInstances();

		bool								CreateDeviceObjects();
		void								DestroyDeviceObjects();

		void								Update();
		void								Deform();
		void								Render();
		unsigned							GetAliveEntityCount() const;
		void								RenderShadowMainInstance();
		void								RenderShadowAllInstances();
		// C1+C2: metin/stones — full mob cast into C2 ghosts under terrain max().
		void								RenderShadowStoneInstances();
		// Changes when a stone spawns/dies — Mid shadow amortization must rebuild.
		DWORD								GetStoneShadowSignature();
		void								RenderCollision();

		// Create/Delete Instance
		CInstanceBase *						CreateInstance(const CInstanceBase::SCreateData& c_rkCreateData);
		CInstanceBase *						RegisterInstance(DWORD VirtualID);

		void								DeleteInstance(DWORD VirtualID);
		// Hard-delete ground horse NPCs (alive + fade list) matching mount race near pos.
		// Stops summon horse + ridden SHORSE twin after MountHorse / HorseSummon(false).
		void								PurgeGroundMountDuplicates(DWORD dwMountRace, float fNearX, float fNearY, float fMaxDist = 1200.0f);
		void								DeleteInstanceByFade(DWORD VirtualID);
		void								DeleteVehicleInstance(DWORD VirtualID);
		void								PurgeShadowBanView();

#ifdef HIDE_OBJECTS
		void								SetVisibleShops(bool visible);
#endif
		
		void 								DestroyAliveInstanceMap();
		void 								DestroyDeadInstanceList();

		inline CharacterIterator			CharacterInstanceBegin() { return CharacterIterator(m_kAliveInstMap.begin());}
		inline CharacterIterator			CharacterInstanceEnd() { return CharacterIterator(m_kAliveInstMap.end());}

		// Mass despawn (/fake_player logout all, crowd leaving view): instance
		// teardown is time-sliced so hundreds of deletes never land in one frame.
		static LONGLONG DeleteBudget_Now();
		static bool DeleteBudget_Over(LONGLONG qpcStart, double ms);
		// Per log window: instances destroyed and total teardown time.
		static void DeleteStats_Consume(unsigned* pCount, double* pMs, unsigned* pMaxFrame);
		static void DeleteStats_NoteBatch(unsigned n);
		// Monotonic totals (QPC ticks / counts) of actor create + destroy work,
		// diffed per frame by the hitch recorder in render_cost_log.
		static void LifetimeStats_Get(LONGLONG* pCreateTicks, unsigned* pCreates, LONGLONG* pDeleteTicks, unsigned* pDeletes);

#ifdef ENABLE_DEBUG_OVERLAY
		DWORD GetAliveCharacterCount() const { return static_cast<DWORD>(m_kAliveInstMap.size()); }
		DWORD GetDeadInstanceCount() const { return static_cast<DWORD>(m_kDeadInstList.size()); }
		DWORD GetLastRenderListCount() const { return m_dwLastRenderListCount; }
		DWORD GetLastRenderIndividualCount() const { return m_dwLastRenderIndividualCount; }
		DWORD GetLastRenderMetinVtfSkipCount() const { return m_dwLastRenderMetinVtfSkipCount; }
		DWORD GetLastRenderSkinnedInstSkipCount() const { return m_dwLastRenderSkinnedInstSkipCount; }
		DWORD GetLastRenderHybridLeftoverCount() const { return m_dwLastRenderHybridLeftoverCount; }
		DWORD GetLastAlonePcCount() const { return m_dwLastAlonePc; }
		DWORD GetLastAlonePetCount() const { return m_dwLastAlonePet; }
		DWORD GetLastAloneMountCount() const { return m_dwLastAloneMount; }
		DWORD GetLastAloneOtherCount() const { return m_dwLastAloneOther; }
#endif

		// Access Instance
		void								SelectInstance(DWORD VirtualID);
		CInstanceBase *						GetSelectedInstancePtr();
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
		bool								GetMetinQueueScreenBounds(DWORD dwVID, RECT& rkRect) const;
#endif

		CInstanceBase *						GetInstancePtr(DWORD VirtualID);
		CInstanceBase *						GetInstancePtrByName(const char *name);

		// Pick
		int									PickAll();
		CInstanceBase *						GetCloseInstance(CInstanceBase * pInstance);

		// Refresh TextTail
		void								RefreshAllPCTextTail();
		void								RefreshAllInstanceTextTail();
		void								RefreshAllGuildMark();
		void								RefreshGuildSymbol(DWORD dwGuildID = 0);

	protected:
		void								UpdateTransform();
		void								UpdateDeleting();

#ifdef ENABLE_ENTITY_LOADING
	// Entity
	public:
		void CreateEntity(const DWORD c_dwVID, CInstanceBase::SCreateData& c_rkCreateData);
		void ClearEntityMap();

	protected:
		using EntityMap = std::map<DWORD, CInstanceBase::SCreateData>;
		EntityMap m_kEntityMap;
#endif

	protected:
		void __Initialize();

		void __DeleteBlendOutInstance(CInstanceBase* pkInstDel);

		void __OLD_Pick();
		void __NEW_Pick();

		void __UpdateSortPickedActorList();
		void __UpdatePickedActorList();
		void __SortPickedActorList();

		void __RenderSortedAliveActorList();
		void __RenderSortedDeadActorList();
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
		void __UpdateMetinQueueScreenBounds();
#endif

	protected:
		CInstanceBase *						m_pkInstMain;
		CInstanceBase *						m_pkInstPick;
		CInstanceBase *						m_pkInstBind;
		Vector2							m_v2PickedInstProjPos;

		TCharacterInstanceMap				m_kAliveInstMap;
		// v106 (ATH64_ALIVE_HASH_INDEX): O(1) VID -> instance mirror of
		// m_kAliveInstMap (same keys, same pointers; updated at every
		// insert/erase/clear). Only GetInstancePtr reads it; iteration order still
		// comes from the std::map. Member is unconditional so the class layout is
		// identical in every TU regardless of include order of Locale_inc.h.
		std::unordered_map<DWORD, CInstanceBase*>	m_kAliveInstIndex;
		TCharacterInstanceList				m_kDeadInstList;
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
		std::map<DWORD, RECT>				m_kMetinQueueScreenBounds;
#endif

		std::vector<CInstanceBase*>			m_kVct_pkInstPicked;

		DWORD								m_adwPointEffect[255];

#ifdef ENABLE_DEBUG_OVERLAY
		DWORD								m_dwLastRenderListCount;
		DWORD								m_dwLastRenderIndividualCount;
		DWORD								m_dwLastRenderMetinVtfSkipCount;
		DWORD								m_dwLastRenderSkinnedInstSkipCount;
		DWORD								m_dwLastRenderHybridLeftoverCount;
		DWORD								m_dwLastAlonePc;
		DWORD								m_dwLastAlonePet;
		DWORD								m_dwLastAloneMount;
		DWORD								m_dwLastAloneOther;
#endif

	public:
		class CharacterIterator
		{
		public:
			CharacterIterator(){}
			CharacterIterator(const TCharacterInstanceMap::iterator & it) : m_it(it) {}

			inline CInstanceBase * operator * () {	return m_it->second; }

			inline CharacterIterator & operator ++()
			{
				++m_it;
				return *this;
			}

			inline CharacterIterator operator ++(int)
			{
				CharacterIterator new_it = *this;
				++(*this);
				return new_it;
			}

			inline CharacterIterator & operator = (const CharacterIterator & rhs)
			{
				m_it = rhs.m_it;
				return (*this);
			}

			inline bool operator == (const CharacterIterator & rhs) const
			{
				return m_it == rhs.m_it;
			}

			inline bool operator != (const CharacterIterator & rhs) const
			{
				return m_it != rhs.m_it;
			}

			private:
				TCharacterInstanceMap::iterator m_it;
		};
};
