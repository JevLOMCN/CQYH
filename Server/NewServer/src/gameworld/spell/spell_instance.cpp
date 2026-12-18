#include "stdafx.h"
#include "ws_team_effects.h"
#include "ws_wushuang_runtime.h"
#include "ws_dragon_effects.h"
#include "excellent_effects.h"
#include "mage_skills.h"
#include "ws_appearance_runtime.h"
#include "mount_selection_policy.h"
#include "missile.h"
#include "missile_data.h"
#include "spell_instance.h"
#include "spell_data.h"
#include "spell_def.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "character.h"
#include "role.h"
#include "sorcerer_clone.h"
#include "rogue_dart.h"
#include "spear_skills.h"
#include "taoist_skills.h"
#include "region.h"
#include "game_world.h"
#include "modifier_tree.h"
#include "message_handler.h"
#include "level_data.h"
#include "profile.h"

CSpellInstance::CSpellInstance(void)
{
	m_nCasterFaceDirection = 0;
	m_nAttackForce = 0;
	m_dwFromObjID = 0;
	m_nStartFrm = 0;
	m_llInitX = 0;
	m_llInitY = 0;
	m_llInitZ = 0;

	m_nWeaponSpeedFactor = 0;
	m_nWeaponStiffFactor = 0;
	m_nAtkSpeedFactor = 0;

	m_nSpellSerial = 0;
	m_nCastSerial = 0;
	m_nEffectSerial = MAX_EX_CAST;

	m_nPrepareTimeMinFrm = 0;
	m_nPrepareTimeMaxFrm = 0;
	m_nIntervalFrm = 0;
	m_nHardTimeFrm = 0;
	m_nResetTimeFrm = 0;
	m_nCacheTimeFrm = 0;
	m_nAccumulateTimeMaxFrm = 0;
	m_nStiffFrm = 0;
	m_bHitTarget = FALSE;
	m_bHitRole = FALSE;
	m_bFastStop = FALSE;
	m_bSelfCanceled = FALSE;
	m_bInstantDismount = FALSE;
	memset(m_nExCastFrm, 0, sizeof(m_nExCastFrm));
	m_StackNode.pNext = NULL;
}

CSpellInstance::~CSpellInstance(void)
{
}

BOOL CSpellInstance::Init(CSpell* pInfo, CCharacter* poChar, UINT32 dwFromObjID, INT32 dwStartFrm, INT64 llInitX, INT64 llInitY, INT64 llInitZ)
{
	INT32 nWeaponType = 0;

	LOG_PROCESS_ERROR(pInfo);
	LOG_PROCESS_ERROR(poChar);

	pInfo->CopyTo(this);
    cqyh::team_pve::Prepare(poChar,this);
	if(!cqyh::excellent::IsCopySpell(poChar,this))cqyh::mage::Prepare(poChar,this);
    cqyh::excellent::Prepare(poChar,this);
    cqyh::wushuang::Prepare(poChar,this);
	// Riding while already mounted is an exit operation. Keep the ordinary
	// spell validation/serial/ack path, but never enter its mount-up preparation.
	m_bInstantDismount = GetID() == cqyh::mount::RidingSpell
		&& poChar->GetObjType() == otRole && poChar->GetCurrentMountID() != 0;

	ClearBulletList();

	m_nAttackForce = 0;
	m_dwFromObjID = dwFromObjID;
	m_nStartFrm = dwStartFrm;
	m_llInitX = llInitX;
	m_llInitY = llInitY;
	m_llInitZ = llInitZ;
	m_nWeaponSpeedFactor = RATE_MAX;
	m_nWeaponStiffFactor = RATE_MAX;
	m_nPrepareTimeMinFrm = 0;
	m_nPrepareTimeMaxFrm = 0;
	m_nIntervalFrm = 0;
	m_nHardTimeFrm = 0;
	m_nResetTimeFrm = 0;
	m_nCacheTimeFrm = 0;


	m_nSpellSerial = poChar->GetSpellSerial();
	m_nCastSerial = 0;
	m_nEffectSerial = MAX_EX_CAST;

	m_bHitTarget = FALSE;
	m_bHitRole = FALSE;
	m_bFastStop = FALSE;
	m_bSelfCanceled = FALSE;
	m_nAtkSpeedFactor = RATE_MAX;
	m_FlagBits.ResetFlag();
	m_StackNode.pNext = NULL;


	nWeaponType = poChar->GetWeaponType();
	LOG_PROCESS_ERROR(nWeaponType > WEAPONTYPE_INVALID && nWeaponType < WEAPONTYPE_TOTAL);


	if(m_Data.m_nAttrTable[satAffectedByWeaponSpeed])
	{
		m_nWeaponSpeedFactor = g_GWConfig.BaseWeaponSpeed[nWeaponType];
		m_nWeaponStiffFactor = g_GWConfig.BaseWeaponStiffFactor[nWeaponType];
	}


	if(m_Data.m_nAttrTable[satAffectedByAtkSpeed])
	{
		m_nAtkSpeedFactor = poChar->GetAttr(s_SpeedTable[m_Data.m_nAttrTable[satAttackType]]);
	}

	m_nAtkSpeedFactor = m_nAtkSpeedFactor <= 0 ? RATE_MAX : m_nAtkSpeedFactor;


	return TRUE;
Exit0:
	return FALSE;
}

void CSpellInstance::Release(void)
{
	cqyh::mage::ResetSpell(this);
	m_Scanner.UnInit();

	CGameWorld::GetInstance().DelSpellInstance(this);
}

void CSpellInstance::ResetTimeParam(void)
{
    // Local instance only. Node 103 is the native area scan, not a client tree ID.
    if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1)){
        for(int i=0;i<MAX_EX_CAST;++i){
            m_Data.m_ExCastPoint[i].m_nExCastTime=0;
            m_Data.m_ExCastPoint[i].m_nExOnCast=0;
            m_nExCastFrm[i]=0;
        }
        m_Data.m_nAttrTable[satOnCast]=GetRuneSlot()==0?103:0;
        if(GetRuneSlot()==1){
            m_Data.m_nAttrTable[satBeforeEffect]=0; // legacy 6667 applied once
            for(int i=0;i<3;++i){
                m_Data.m_ExCastPoint[i].m_nExCastTime=700+400*i;
                m_Data.m_ExCastPoint[i].m_nExOnCast=103;
            }
        }
    }
	m_nPrepareTimeMinFrm = CONVERT_TIME(((m_Data.m_nAttrTable[satPrepareTimeMin] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
	m_nPrepareTimeMaxFrm = CONVERT_TIME(((m_Data.m_nAttrTable[satPrepareTimeMax] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
	m_nIntervalFrm = CONVERT_TIME(((m_Data.m_nAttrTable[satInterval] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
	m_nHardTimeFrm = CONVERT_TIME(((m_Data.m_nAttrTable[satHardTime] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
	m_nResetTimeFrm = CONVERT_TIME(m_Data.m_nAttrTable[satResetTime]);
	m_nCacheTimeFrm = CONVERT_TIME(((m_Data.m_nAttrTable[satCacheTime] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
	m_nAccumulateTimeMaxFrm = m_Data.m_nAttrTable[satAccumulateTimeMax] > 0 ? CONVERT_TIME(((m_Data.m_nAttrTable[satAccumulateTimeMax] * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX)) : 1;
	m_nStiffFrm = CONVERT_TIME(m_Data.m_nAttrTable[satBaseStiffTime] * m_nWeaponStiffFactor / RATE_MAX);

	for(INT32 i = 0; i < MAX_EX_CAST; i++)
	{
		if(m_Data.m_ExCastPoint[i].m_nExCastTime > 0)
		{
			m_nExCastFrm[i] = CGameWorld::GetInstance().GetGameFrame() + CONVERT_TIME(((m_Data.m_ExCastPoint[i].m_nExCastTime * RATE_MAX / m_nAtkSpeedFactor) * m_nWeaponSpeedFactor / RATE_MAX));
		}
	}
    // WS_RAIN_TIMING. Absolute points from start, never attack-speed scaled twice.
    if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1)){
        constexpr int WaveCount=3;
        static_assert(MAX_EX_CAST>=5);
        const bool rain=GetRuneSlot()==1;
        const auto frame=CGameWorld::GetInstance().GetGameFrame();
        m_nPrepareTimeMinFrm=CONVERT_TIME(rain?201:180);
        m_nHardTimeFrm=CONVERT_TIME(rain?2125:1563)-m_nPrepareTimeMinFrm;
        m_Data.m_nAttrTable[satHardTimeAffectedByCharLevel]=0;
        m_nExCastFrm[3]=frame+CONVERT_TIME(225);
        if(!rain)m_nExCastFrm[4]=frame+CONVERT_TIME(500);
        else for(int k=0;k<WaveCount;++k)m_nExCastFrm[k]=frame+CONVERT_TIME(700+400*k);
    }
	if (m_bInstantDismount)
	{
		m_nPrepareTimeMinFrm = m_nPrepareTimeMaxFrm = 0;
		m_nHardTimeFrm = m_nResetTimeFrm = m_nCacheTimeFrm = m_nStiffFrm = 0;
	}
}

BOOL CSpellInstance::DoEffect(CCharacter* poCaster)
{
	INT32 nRetCode = 0;
	INT32 nResCost = 0;
	BOOL chargedThrust = FALSE;
    const bool dragonDamageCopy=cqyh::dragon::IsEffectCopy(poCaster,this);

	CSceneObject* poFromObj = NULL;
	CRegion* poRegion = NULL;

	m_nCastSerial++;
	m_nEffectSerial = MAX_EX_CAST;
	ClearBulletList();

	nResCost = GetConsumeAttr(satDurativeCostValue) + (INT64)GetConsumeAttr(satDurativeCostValuePct) * poCaster->GetAttr(catMaxMp) / RATE_MAX;
    PROCESS_ERROR(poCaster->GetObjType()!=otRole||cqyh::wushuang::CanCast(static_cast<CRole*>(poCaster),GetID()));
    if(!GetConsumeAttr(satInitialCostValue)&&!GetConsumeAttr(satInitialCostValuePct))cqyh::wushuang::AdjustCost(poCaster,this,nResCost);

	if (nResCost >= 0)
		PROCESS_ERROR(nResCost <= poCaster->GetMp());

	poFromObj = CGameWorld::GetInstance().FindValidObj(m_dwFromObjID);
	PROCESS_ERROR(poFromObj);

	GetScanner().SetCenterPt(poFromObj->GetX(), poFromObj->GetY(), poFromObj->GetZ());
	GetScanner().SetDirection(poFromObj->GetFaceDirection());

	if(GetAttr(satLockType) == spltObject)
	{
		CCharacter* target = CGameWorld::GetInstance().FindValidCharacter(GetScanner().GetLockedTarget());
		if(target != NULL)
		{
			nRetCode = poCaster->CheckTargetPos(poFromObj, this, target->GetX(), target->GetY(), target->GetZ(), target->GetRadius(), GetAttr(satTolerantGrids));
			PROCESS_ERROR(nRetCode == errSuccess);

			nRetCode = poCaster->CheckTarget(this, target);
			PROCESS_ERROR(nRetCode == errSuccess);
		}
	}

	poRegion = poCaster->GetRegion();
	LOG_PROCESS_ERROR(poRegion);

    if(!dragonDamageCopy){
        cqyh::dragon::Committed(poCaster,this);
        cqyh::wushuang::Committed(poCaster,this);
        cqyh::mage::Committed(poCaster,this);
        if(poCaster->GetObjType()==otRole)cqyh::appearance::Cast(static_cast<CRole*>(poCaster),GetID());
    }
	poCaster->ApplyModifierTree(GetAttr(satOnCast), this);
    cqyh::team_pve::Committed(poCaster,this);
    if (GetID() == 3212 && poCaster->GetObjType() == otRole)
        cqyh::sorcerer_clone::Summon(poCaster, this);
    // Mount-up retains its original preparation. An accepted mount-exit cast
    // completes synchronously, and can only dismount (never accidentally remount
    // if another native effect removed the mount during validation).
    if (GetID() == cqyh::mount::RidingSpell && poCaster->GetObjType() == otRole)
    {
        if (m_bInstantDismount) static_cast<CRole*>(poCaster)->OffMount();
        else static_cast<CRole*>(poCaster)->MountSoulOperate(4, 0, 0);
    }

//	if(m_bHitTarget)
//	{
//		nResCost = nResCost + GetConsumeAttr(satModifierCostValue) + (INT64)GetConsumeAttr(satModifierCostValuePct) * poCaster->GetAttr(catMaxMp) / RATE_MAX;
//	}

	poCaster->ChangeMp(-nResCost);

    if(!dragonDamageCopy){chargedThrust=cqyh::spear::ConsumeThrust(poCaster,this);cqyh::taoist::AfterCast(poCaster,this);}
	if(GetAttr(satCoolDownTriggerType) == spcdtOnCast && !cqyh::rogue_dart::IsRecall(this) && !chargedThrust)
	{
		INT32 nCoolDownFrm = GetSelfCoolDownFrm();
		poCaster->AddCooldown(MakeCoolDownID(COOLDOWN_SPELL, GetID()), nCoolDownFrm);

		// group cooldown
		{
			for(INT32 i = 0; i < m_Data.m_nCdGrpCount; i++)
			{
				nCoolDownFrm = m_Data.m_CdGrp[i].m_nCdGrpValue;
				poCaster->AddCooldown(MakeCoolDownID(COOLDOWN_GROUP, m_Data.m_CdGrp[i].m_nCdGrpID), nCoolDownFrm);
			}
		}
	}

    if(GetAttr(satCoolDownTriggerType)==spcdtOnCast&&!cqyh::rogue_dart::IsRecall(this)&&!chargedThrust)cqyh::dragon::CooldownWritten(poCaster,this);
	if (poCaster->GetObjType() == otRole && GetAttr(satDuraCost))
	{
		CItemBag* poItemBag = ((CRole*)poCaster)->GetItemBag();
		LOG_PROCESS_ERROR(poItemBag);

		poItemBag->LoseWeaponDur();
	}

#ifndef _ROBOT
    // Applied periodic damage has no second manual action/animation. Real
    // damage/effect packets and standard aura visibility still use WS97/95.
    if(!dragonDamageCopy){nRetCode=CCliMessageHandler::GetInstance().DoCharCastSpell(poFromObj,this,poCaster);LOG_CHECK_ERROR(nRetCode);}
#endif  // _ROBOT

//	{
//		CBullet* poBullet = NULL;
//
//		BeginBullet();
//
//		while((poBullet = NextBullet()) != NULL)
//		{
//			poBullet->Update(poBullet->GetTarget(), CGameWorld::GetInstance().GetGameFrame());
//		}
//	}

	return TRUE;
Exit0:
	return FALSE;
}

void CSpellInstance::TryExCastTrigger(CCharacter* poCaster, INT32 nFrm)
{
	CSceneObject* poFromObj = CGameWorld::GetInstance().FindValidObj(m_dwFromObjID);
	LOG_PROCESS_ERROR(poFromObj);

	GetScanner().SetCenterPt(poFromObj->GetX(), poFromObj->GetY(), poFromObj->GetZ());
	GetScanner().SetDirection(poCaster->GetFaceDirection());

	for(INT32 i = 0; i < MAX_EX_CAST; i++)
	{
		if(m_nExCastFrm[i] > 0 && nFrm >= m_nExCastFrm[i])
		{
            if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1) && i>=3){
                if(m_nCastSerial==0)continue; // preparation still running
                m_nExCastFrm[i]=0;
#ifndef _ROBOT
                if(i==3){
    // WS_RAIN_VISUAL_25400. This is an impact field, not another hit.
    // Both client and GS declare CQ_MageMissile.25400_Catastrophes.
    // Reference Fire Rain rune places field 1 at 225ms (after windup).
    // Initialize once per manual cast, including empty ground, never per victim.
    if(GetID()==2540 && (GetRuneSlot()==0||GetRuneSlot()==1)
        && poCaster->GetObjType()==otRole && poFromObj==poCaster && poCaster->GetScene()){
        const auto* field=CDataManager<MISSILE_DATA>::GetInstance().GetData(25400);
        if(field){
            INT64 x=0,y=0,z=0;
            GetScanner().GetTargetPt(x,y,z);
            if(auto* visual=CGameWorld::GetInstance().NewMissile()){
                // Native Init copies the template, snaps terrain, sends WS123,
                // publishes to late observers and arms the natural expiry.
                MISSILE_DATA data=*field;
                data.m_nAttr[matOnInit]=data.m_nAttr[matOnCreate]=0;
                data.m_nAttr[matOnScan]=data.m_nAttr[matOnTimeup]=0;
                int ok=visual->Init(&data,poCaster,this,x,y,z+data.m_nAttr[matHeight],GetScanner().GetDirection(),0);
                LOG_CHECK_ERROR(ok);
            }
        }
    }

                }else if(GetRuneSlot()==0 && poCaster->GetObjType()==otRole){
                    const auto saved=m_nEffectSerial;
                    m_nEffectSerial=4;
                    CCliMessageHandler::GetInstance().DoCharCastSpell(poFromObj,this,poCaster);
                    m_nEffectSerial=saved;
                }
#endif
                continue;
            }
//			DBG("Ex Cast id: %d", i);
			m_nEffectSerial = i;

            if(GetID()==1933 && GetRuneSlot()==4)
            {
                // Only this private BloodShadow instance: reference five-hit
                // progression and defense bypass from the second hit onward.
                const INT32 rank=GetLevel();
                GetExParam()->m_nX[2]=i==4?16000+2000*rank:2000+1000*rank+1000*i;
                m_Data.m_nAttrTable[satIgnoreDefense]=i>0?1:0;
            }
            else if(GetID()==1933 && GetRuneSlot()==5 && i==1)
                GetExParam()->m_nX[1]=GetExParam()->m_nX[3];

			if(GetID()==2540 && GetRuneSlot()==1){
                ClearBulletList(); // each wave scans the original ground anchor anew
            }else if(m_Data.m_ExCastPoint[i].m_nExOnCast>0){cqyh::dragon::Committed(poCaster,this);cqyh::mage::Committed(poCaster,this);}
			poCaster->ApplyModifierTree(m_Data.m_ExCastPoint[i].m_nExOnCast, this);
			m_nExCastFrm[i] = 0;

            // Returning Wind refreshes the shot on use, including a dodged
            // arrow. The native event cooldown is saved with the character.
            if (i == 0 && GetID() == 2056 && GetRuneSlot() == 3 && poCaster->GetObjType() == otRole)
            {
                const UINT32 eventID = MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER, 2056);
                CAuraTemplate* recharge = CSpellConfig::GetInstance().FindAuraTemplate(20562);
                if (recharge && poCaster->GetCoolDown().CheckReady(eventID))
                {
                    INT32 interval = CONVERT_TIME(15000);
                    poCaster->AddCooldown(eventID, interval);
                    poCaster->AppendAura(recharge, poCaster, poCaster->GetObjID(), GetExParam(), interval, 0, GetID(), GetLevel());
                    poCaster->ResetCooldown(MakeCoolDownID(COOLDOWN_SPELL, 2056));
                    // The shot also starts its configured group cooldown. A
                    // self-only reset leaves group8 blocking the promised
                    // second shot, including after a normal save/re-entry.
                    // Reset only groups belonging to this actual spell; keep
                    // the separate15s event trigger restriction above.
                    const SPELL_ENTRY* entry = GetData();
                    for (INT32 group = 0; group < entry->m_nCdGrpCount; ++group)
                        poCaster->ResetCooldown(MakeCoolDownID(COOLDOWN_GROUP, entry->m_CdGrp[group].m_nCdGrpID));

                }
            }

#ifndef _ROBOT
			if(GetID()==2540 && GetRuneSlot()==1)
                CCliMessageHandler::GetInstance().DoCharCastSpell(poFromObj,this,poCaster);
            else CCliMessageHandler::GetInstance().DoCharExCastSpell(poFromObj, this, poCaster);
#endif
//			DBG("Ex Cast End.");
		}
	}
Exit0:
	return;
}

INT32 CSpellInstance::GetDelayFrm(CSceneObject* poFromObj, CSceneObject* poTargetObj)
{
	INT32 nDelayFrm = 0;

	INT32 nSpeed = GetAttr(satSpeed);

	if(nSpeed != 0)
	{
		INT64 llDistCM = 0;
		INT64 llDistCM2 = poFromObj->GetDistance3D(poTargetObj) / POINT_PER_CM / POINT_PER_CM;
		llDistCM2 = llDistCM2 / 64 / 64;
		llDistCM2 = llDistCM2 > MAX_SQUARE ? MAX_SQUARE : llDistCM2;

		llDistCM = g_Sqrt((UINT16)llDistCM2) * 64;

		nDelayFrm = CONVERT_TIME(llDistCM * 1000 / nSpeed);
	}

	return nDelayFrm;
}
