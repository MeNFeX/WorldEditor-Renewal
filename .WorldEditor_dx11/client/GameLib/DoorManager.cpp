/**
	@author:	blackdragonx61 / Mali
	@file:		"DoorManager.cpp"
	@date:		20.01.2025
	@github:	github.com/blackdragonx61
	@dev:		metin2.dev/profile/14335-mali
**/

#include "StdAfx.h"

#include "ActorInstance.h"
#include "DoorManager.h"
#include "../EterBase/Utils.h"
#include "../UserInterface/StdAfx.h"
#include "../UserInterface/PythonCharacterManager.h"

#if defined(__BL_STONE_DOOR__)

// Door model configuration - the model that will be used for ALL detected doors
static const char* g_szDoorModelName = "d:/ymir work/npc/stone_door/stone_door.gr2";
static const char* g_szMotionOpenModelName = "d:/ymir work/npc/stone_door/open.gr2";
static const char* g_szMotionCloseModelName = "d:/ymir work/npc/stone_door/close.gr2";
static const char* g_szSoundEffectName = "sound/monster/metinstone/metinstone_crash.wav";
static const float g_fCloseDistance = 1000.0f; // Normal distance for door open/close
static const float g_fMotionSpeed = 2.0f;

// List of filename patterns that should be treated as doors
// ONLY stone_door works because it has the open/close animations
// middledam is just a static wall model without animations!
static const char* g_DoorPatterns[] = {
	"stone_door",		// Stone door model - has open/close animations
	// NOTE: middledam does NOT have animations - it's a static model!
};
static const size_t g_DoorPatternCount = sizeof(g_DoorPatterns) / sizeof(g_DoorPatterns[0]);

enum
{
	OPEN_MOTION = 1,
	CLOSE_MOTION,
};

CDoor::CDoor(CGraphicThingInstance* thingInstance, CAttributeInstance* attributeInstance, const Vector3& position) :
	m_pThingInstance(thingInstance),
	m_pAttributeInstance(attributeInstance),
	m_d3Position(position),
	m_bLocked(false),
	m_bOpened(false)
{
}

CDoor::~CDoor()
{
}

CGraphicThingInstance* CDoor::GetThingInstance() const
{
	return m_pThingInstance;
}

const Vector3& CDoor::GetPosition() const
{
	return m_d3Position;
}

static DWORD s_dwLastDebugTime = 0;

void CDoor::Update()
{
	if (IsLocked())
		return;

	if (!m_pThingInstance)
		return;

	// Always update the animation on the ThingInstance
	// This is needed because map objects are static and don't get updated in the normal render loop
	m_pThingInstance->Update();
	m_pThingInstance->Deform();

	bool bPlayerInRange = false;
	int iPlayerCount = 0;
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	for (CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i != rkChrMgr.CharacterInstanceEnd(); ++i)
	{
		CInstanceBase* pkInstEach = *i;
		if (!pkInstEach)
			continue;

		if (!pkInstEach->IsPC())
			continue;

		iPlayerCount++;
		const Vector3& playerPos = pkInstEach->GetGraphicThingInstanceRef().GetPositionVectorRef();
		float fDistance = GetPixelPositionDistance(m_d3Position, playerPos);

		if (fDistance <= g_fCloseDistance)
		{
			bPlayerInRange = true;
			break;
		}
	}

	if (bPlayerInRange)
		Open();
	else
		Close();
}

bool CDoor::IsPlayerInRange(const Vector3& d3TargetPosition) const
{
	const float fDistance = GetPixelPositionDistance(m_d3Position, d3TargetPosition);
	return fDistance <= g_fCloseDistance;
}

void CDoor::Lock()
{
	m_bLocked = true;
}

void CDoor::Unlock()
{
	m_bLocked = false;
}

bool CDoor::IsLocked() const
{
	return m_bLocked;
}

void CDoor::Open()
{
	if (IsLocked())
		return;
	
	if (IsOpened())
		return;

	if (!m_pThingInstance)
		return;

	// Ensure we're using motion index 0 where we registered the motions
	m_pThingInstance->SetMotionIndex(0);
	
	m_pThingInstance->SetMotion(OPEN_MOTION, 0.1f, 1, g_fMotionSpeed);
	
	CSoundManager::Instance().PlaySound3D(m_d3Position.x, m_d3Position.y, m_d3Position.z, g_szSoundEffectName);
	m_pThingInstance->ClearCollision();
	m_bOpened = true;
}

void CDoor::Close()
{
	if (IsLocked())
		return;

	if (!IsOpened())
		return;

	if (!m_pThingInstance)
		return;

	// Ensure we're using motion index 0 where we registered the motions
	m_pThingInstance->SetMotionIndex(0);
	
	m_pThingInstance->SetMotion(CLOSE_MOTION, 0.1f, 1, g_fMotionSpeed);
	
	CSoundManager::Instance().PlaySound3D(m_d3Position.x, m_d3Position.y, m_d3Position.z, g_szSoundEffectName);

	// Attribute can be null (some map props) or already freed — never deref blindly.
	if (m_pAttributeInstance)
	{
		CAttributeData* pAttrData = m_pAttributeInstance->GetObjectPointer();
		if (pAttrData)
			m_pThingInstance->UpdateCollisionData(&pAttrData->GetCollisionDataVector());
	}

	m_bOpened = false;
}

bool CDoor::IsOpened() const
{
	return m_bOpened;
}

///////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////

CDoorManager::CDoorManager()
{
}

CDoorManager::~CDoorManager()
{
	stl_wipe(m_DoorInstanceVector);
}

bool CDoorManager::GetDoorThingInstance(size_t index, CGraphicThingInstance** pRet) const
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return false;

	*pRet = pDoor->GetThingInstance();
	return true;
}

bool CDoorManager::GetDoorPosition(size_t index, Vector3* d3Ret) const
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return false;

	*d3Ret = pDoor->GetPosition();
	return true;
}

void CDoorManager::Delete(CGraphicThingInstance* pThingInstance)
{
	TDoorInstanceVector::const_iterator it = std::find_if(m_DoorInstanceVector.begin(), m_DoorInstanceVector.end(), FFindDoor(pThingInstance));
	if (it == m_DoorInstanceVector.end())
		return;

	CDoor* pDoor = *it;
	delete pDoor;
	m_DoorInstanceVector.erase(it);
}

bool CDoorManager::IsDoorPattern(const std::string& sFileName) const
{
	// Check if the filename matches any of the door patterns
	for (size_t i = 0; i < g_DoorPatternCount; ++i)
	{
		if (sFileName.find(g_DoorPatterns[i]) != std::string::npos)
			return true;
	}
	return false;
}

const char* CDoorManager::GetDoorModelName() const
{
	return g_szDoorModelName;
}

bool CDoorManager::IsMiddleDamFileName(const std::string& sFileName) const
{
	return IsDoorPattern(sFileName);
}

void CDoorManager::Register(const std::string& sFileName, CGraphicThingInstance* pThingInstance, CAttributeInstance* pAttributeInstance, const Vector3& d3Position)
{
	// Check if this filename matches any door pattern
	if (!IsDoorPattern(sFileName))
		return;

	if (!pThingInstance)
		return;

	if (IsDoor(pThingInstance))
		return;

	// Load open motion
	CGraphicThing* pOpenMotionThing = (CGraphicThing*)CResourceManager::Instance().GetResourcePointer(g_szMotionOpenModelName);
	if (!pOpenMotionThing)
	{
		TraceError("CDoorManager::Register - ERROR: Cannot load open motion: %s", g_szMotionOpenModelName);
		return;
	}

	// Load close motion
	CGraphicThing* pCloseMotionThing = (CGraphicThing*)CResourceManager::Instance().GetResourcePointer(g_szMotionCloseModelName);
	if (!pCloseMotionThing)
	{
		TraceError("CDoorManager::Register - ERROR: Cannot load close motion: %s", g_szMotionCloseModelName);
		return;
	}

	// Get current motion index and set it to 0 for our door system
	// DWORD dwCurrentMotionIndex = pThingInstance->GetMotionIndex();
	// TraceError("CDoorManager::Register - Current MotionIndex: %d, setting to 0", dwCurrentMotionIndex);
	pThingInstance->SetMotionIndex(0);

	// Register the open/close motions on the existing model
	// RegisterMotionThing(dwMotionIndex, dwMotionKey, pMotionThing)
	// SetMotion uses m_roMotionThingMap[GetMotionIndex()][dwMotionKey]
	pThingInstance->RegisterMotionThing(0, OPEN_MOTION, pOpenMotionThing);
	pThingInstance->RegisterMotionThing(0, CLOSE_MOTION, pCloseMotionThing);
	// TraceError("CDoorManager::Register - Motions registered at index 0 with keys OPEN=%d, CLOSE=%d", OPEN_MOTION, CLOSE_MOTION);

	// Set the door to closed state initially by playing the close animation
	pThingInstance->SetMotion(CLOSE_MOTION, 0.0f, 1, 100.0f); // Very fast to set initial pose
	pThingInstance->Update();
	pThingInstance->Deform();
	// TraceError("CDoorManager::Register - Door set to initial CLOSED state");

	CDoor* pDoor = new CDoor(pThingInstance, pAttributeInstance, d3Position);
	m_DoorInstanceVector.push_back(pDoor);
	// TraceError("CDoorManager::Register - Door registered successfully! Total doors: %d", m_DoorInstanceVector.size());
}

static bool s_bFirstUpdate = true;

void CDoorManager::Update()
{
	for (size_t i = 0; i < GetDoorCount(); i++)
	{
		CDoor* pDoor = m_DoorInstanceVector[i];
		if (!pDoor)
			continue;
		pDoor->Update();
	}
}

bool CDoorManager::IsMiddleDamCRC(DWORD dwCRC) const
{
	switch (dwCRC)
	{
	case 95420899: //a1-middledam-01.prb
	case 2651116942: //b1-middledam-01.prb
	case 1819248119: //c1-middledam-01.prb
		return true;
	default:
		return false;
	}
}

DWORD CDoorManager::GetStoneDoorCRC() const
{
	return 2020435970; // stone_door.gr2.prb
}

size_t CDoorManager::GetDoorCount() const
{
	return m_DoorInstanceVector.size();
}

CDoor* CDoorManager::GetDoor(size_t index) const
{
	if (index >= GetDoorCount())
		return NULL;

	return m_DoorInstanceVector[index];
}

bool CDoorManager::IsDoor(CGraphicThingInstance* pThingInstance) const
{
	TDoorInstanceVector::const_iterator it = std::find_if(m_DoorInstanceVector.begin(), m_DoorInstanceVector.end(), FFindDoor(pThingInstance));
	return it != m_DoorInstanceVector.end();
}

void CDoorManager::LockDoor(size_t index)
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return;

	pDoor->Lock();
}

void CDoorManager::LockDoorAll()
{
	for (size_t i = 0; i < GetDoorCount(); i++)
		LockDoor(i);
}

void CDoorManager::UnlockDoor(size_t index)
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return;

	pDoor->Unlock();
}

void CDoorManager::UnlockDoorAll()
{
	for (size_t i = 0; i < GetDoorCount(); i++)
		UnlockDoor(i);
}

bool CDoorManager::IsDoorLocked(size_t index, bool* bRet) const
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return false;

	*bRet = pDoor->IsLocked();
	return true;
}

void CDoorManager::OpenDoor(size_t index)
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return;

	//pDoor->Unlock();
	pDoor->Open();
	//pDoor->Lock();
}

void CDoorManager::OpenDoorAll()
{
	for (size_t i = 0; i < GetDoorCount(); i++)
		OpenDoor(i);
}

void CDoorManager::CloseDoor(size_t index)
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return;

	//pDoor->Unlock();
	pDoor->Close();
	//pDoor->Lock();
}

void CDoorManager::CloseDoorAll()
{
	for (size_t i = 0; i < GetDoorCount(); i++)
		CloseDoor(i);
}

bool CDoorManager::IsDoorOpened(size_t index, bool* bRet) const
{
	CDoor* pDoor = GetDoor(index);
	if (!pDoor)
		return false;

	*bRet = pDoor->IsOpened();
	return true;
}

#endif // __BL_STONE_DOOR__
