/**
	@author:	blackdragonx61 / Mali
	@file:		"DoorManager.h"
	@date:		20.01.2025
	@github:	github.com/blackdragonx61
	@dev:		metin2.dev/profile/14335-mali
**/

#ifndef __DOOR_MANAGER_H__
#define __DOOR_MANAGER_H__

#include "../UserInterface/Locale_inc.h"

#if defined(__BL_STONE_DOOR__)

class CDoor
{
	public:
		CDoor(CGraphicThingInstance* thingInstance, CAttributeInstance* attributeInstance, const Vector3& position);
		virtual ~CDoor();

		CGraphicThingInstance*		GetThingInstance() const;
		const Vector3&			GetPosition() const;
		
		void						Update();
		bool						IsPlayerInRange(const Vector3& d3TargetPosition) const;
		
		void						Lock();
		void						Unlock();
		bool						IsLocked() const;

		void						Open();
		void						Close();
		bool						IsOpened() const;
	
	protected:
		CGraphicThingInstance*		m_pThingInstance;
		CAttributeInstance*			m_pAttributeInstance;
		Vector3					m_d3Position;
		bool						m_bLocked;
		bool						m_bOpened;
};

class CDoorManager : public CSingleton<CDoorManager>
{
	public:
		struct FFindDoor
		{
			FFindDoor(CGraphicThingInstance* instance) :
				thingInstance(instance)
			{}

			bool operator() (CDoor* door)
			{
				return door->GetThingInstance() == thingInstance;
			}

			CGraphicThingInstance* thingInstance;
		};
		
		CDoorManager();
		~CDoorManager();

		bool						GetDoorThingInstance(size_t index, CGraphicThingInstance** pRet) const;
		bool						GetDoorPosition(size_t index, Vector3* d3Ret) const;
		
		void						Delete(CGraphicThingInstance* pThingInstance);
		void						Register(const std::string& sFileName, CGraphicThingInstance* pThingInstance, CAttributeInstance* pAttributeInstance, const Vector3& d3Position);
		void						Update();

		bool						IsMiddleDamCRC(DWORD dwCRC) const;
		bool						IsMiddleDamFileName(const std::string& sFileName) const;
		bool						IsDoorPattern(const std::string& sFileName) const;
		const char*					GetDoorModelName() const;
		DWORD						GetStoneDoorCRC() const;
		
		size_t						GetDoorCount() const;
		CDoor*						GetDoor(size_t index) const;
		bool						IsDoor(CGraphicThingInstance* pThingInstance) const;

		void						LockDoor(size_t index);
		void						LockDoorAll();
		void						UnlockDoor(size_t index);
		void						UnlockDoorAll();
		bool						IsDoorLocked(size_t index, bool* bRet) const;

		void						OpenDoor(size_t index);
		void						OpenDoorAll();
		void						CloseDoor(size_t index);
		void						CloseDoorAll();
		bool						IsDoorOpened(size_t index, bool* bRet) const;

	private:
		typedef std::vector<CDoor*>	TDoorInstanceVector;
		TDoorInstanceVector			m_DoorInstanceVector;
};

#endif // __BL_STONE_DOOR__

#endif // __DOOR_MANAGER_H__
