#include "stdafx.h"
#include "ws_strengthen_effects.h"
#include "ws_team_effects.h"
#include "ws_wushuang_runtime.h"
#include "ws_rift_service.h"
#include "ws_wushuang_sword.h"
#include "ws_dragon_effects.h"
#include "excellent_effects.h"
#include "equipment_extra.h"
#include "ws_f12_protect.h"
#include "mage_skills.h"
#include "ws_appearance_runtime.h"
#include "mount_effects.h"
#include "attribute/ws_class_attack_policy.h"
#include "role.h"
#include "item_bag.h"
#include <cstdlib>
#include <cstring>
#include "modifier_tree.h"

namespace {
INT32 ApplyBulletNode(INT32 nodeID, void* target, ExtraParam* param)
{
    CModifierTree& tree = CModifierTree::GetInstance();
    if (nodeID && tree.GetGlobalNodeType(nodeID) != mttBullet)
    {
        WRN("Rejected non-bullet effect node %d", nodeID);
        return mrcError;
    }
    return tree.ApplyGlobalNode(nodeID, target, param);
}
}
#include "spell_bullet.h"
#include "npc.h"
#include "npc_data.h"
#include "ws_team_pve_attack_policy.h"
#include "rogue_combo.h"
#include "rogue_kill.h"
#include "rogue_smoke.h"
#include "rogue_poison.h"
#include "rogue_strengthen.h"
#include "spear_skills.h"
#include "warrior_skills.h"
#include "taoist_skills.h"
#include "spell_data.h"
#include "character.h"
#include "game_world.h"
#include "message_handler.h"
#include "modifier_tree.h"
#include "spell_instance.h"
#include "missile.h"
#include "attr_conversion_data.h"
#include "message_handler.h"
#include "server_config.h"
#include "guild_mgr.h"
#include "level_damage_mod_data.h"
#include "sorcerer_cond_switch_policy.h"
#include "sorcerer_summon.h"
#include "sorcerer_clone.h"
#include "archer_rapid_policy.h"
#include "ws_monster_cut.h"

CBullet::CBullet(void)
{
	memset(&m_SpellData, 0, sizeof(m_SpellData));

	m_ListNode.pNext = NULL;
	m_ListNode.pPrev = NULL;

	m_dwCasterCharID = 0;
	m_dwTimeupFrm = 0;
	m_dwFromObjID = 0;
	m_nDelayFrm = 0;
	m_poTarget = NULL;
	m_bRemoveFlag = FALSE;
	m_nDodgeRate = 0;
	m_nParryRate = 0;
	m_nBlockRate = 0;
	m_nCritRate = 0;

	m_bFrontAttack = TRUE;
	m_bFromMissile = FALSE;
	m_bTargetLocked = FALSE;

	m_poEventOwner = NULL;

	m_nAtkHi = 0;
	m_nAtkLo = 0;
	m_llAtkRandom = 0;
	m_llAttackX = 0;
	//m_llAttackX2 = 0;
	//m_llAttackX3 = 0;
	m_nY3 = 0;
	m_llEffectValue = 0;
	m_nSpellEffectValue = 0;

	m_llTargetX = 0;
	m_llTargetY = 0;
	m_llTargetZ = 0;

	m_nParam1 = 0;
	m_nParam2 = 0;
	m_nSpellSerial = 0;
	m_nCastSerial = 0;
	m_nCasterLevel = 0;
	m_nStiffFrm = 0;
	m_nStiffRandomNum = 0;
	m_nThreatValue = 0;
	m_nEffectSerial = 0;
	m_nTargetHpChangeValue = 0;
	m_nIndex = 0;
	m_eBulletType = 0;
	m_nHitRecovery = 0;

	m_pCasterLevel = NULL;
	m_pTargetLevel = NULL;
	m_CreateFunc[betDamage] = &CBullet::_OnCreateDamage;
	m_CreateFunc[betHeal] = &CBullet::_OnCreateHeal;
	m_CreateFunc[betNone] = &CBullet::_OnCreateNone;

	m_RollFunc[spjtDirectly] = NULL;
	m_RollFunc[spjtPhy] = &CBullet::_OnRollPhy;
	m_RollFunc[spjtMag] = &CBullet::_OnRollMag;

	m_TimeupFunc[betDamage] = &CBullet::_OnTimeupDamage;
	m_TimeupFunc[betHeal] = &CBullet::_OnTimeupHeal;
	m_TimeupFunc[betNone] = &CBullet::_OnTimeupNone;

	m_AfterEffectFunc[betDamage] = &CBullet::_AfterDamageEffectProcess;
	m_AfterEffectFunc[betHeal] = &CBullet::_AfterHealEffectProcess;
	m_AfterEffectFunc[betNone] = &CBullet::_AfterNoneEffectProcess;
}

CBullet::~CBullet(void)
{
}


BOOL CBullet::Init(INT32 eEffectType, INT32 nCastSerial, INT32 nEffectSerial, INT32 nIndex, INT32 nDelayFrm)
{
    cqyh::wushuang::ResetBullet(this);
    cqyh::dragon::ResetBullet(this);
	cqyh::mage::ResetBullet(this);
	cqyh::warrior::ResetBullet(this);
	cqyh::archer::ResetRapid(this);
	LOG_PROCESS_ERROR(eEffectType > betInvalid && eEffectType < betTotal);

	memset(&m_SpellData, 0, sizeof(m_SpellData));
	memset(&m_ExParam, 0, sizeof(m_ExParam));

	m_ListNode.pNext = NULL;
	m_ListNode.pPrev = NULL;

	m_eBulletType = eEffectType;
	m_dwCasterCharID = 0;
	m_dwTimeupFrm = 0;
	m_dwFromObjID = 0;
	m_nDelayFrm = 0;
	m_poTarget = NULL;
	m_bRemoveFlag = FALSE;
	m_nDodgeRate = 0;
	m_nParryRate = 0;
	m_nBlockRate = 0;
	m_nCritRate = 0;
	m_bFromMissile = FALSE;
	m_bTargetLocked = FALSE;

	m_oEffectFlag.ResetFlag();
	m_oSpellFlag.ResetFlag();

	m_poEventOwner = NULL;

	m_nAtkHi = 0;
	m_nAtkLo = 0;
	m_llAtkRandom = 0;
	m_llAttackX = 0;

	m_nY3 = 0;
	m_llEffectValue = 0;
	m_nSpellEffectValue = 0;

	m_nParam1 = 0;
	m_nParam2 = 0;
	m_nSpellSerial = 0;
	m_nCasterLevel = 0;
	m_nIndex = 0;
	m_nStiffFrm = 0;
	m_nStiffRandomNum = 0;
	m_nThreatValue = 0;
	m_nCastSerial = nCastSerial;
	m_nEffectSerial = nEffectSerial;
	m_nTargetHpChangeValue = 0;
	m_nIndex = nIndex;

	m_llTargetX = 0;
	m_llTargetY = 0;
	m_llTargetZ = 0;

	m_pCasterLevel = NULL;
	m_pTargetLevel = NULL;

	m_nDelayFrm = nDelayFrm;
	m_dwTimeupFrm = CGameWorld::GetInstance().GetGameFrame() + m_nDelayFrm;

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CBullet::_OnCreate(const SPELL_ENTRY* data, const ExtraParam* exparam, CCharacter* poCaster, CCharacter* poTarget, CSceneObject* poFromObj)
{
	INT32 nRetCode = 0;
	INT32 nMissRand = 0;
	INT32 nSpeed = data->m_nAttrTable[satSpeed];
	INT32 nAtkParam = 0;

	LOG_PROCESS_ERROR(poCaster);
	LOG_PROCESS_ERROR(poTarget);

	memcpy(&m_SpellData, data, sizeof(m_SpellData));
    if (poCaster->GetObjType()==otNpc)
        if (const auto* npc=static_cast<CNpc*>(poCaster)->GetNpcData(); npc && cqyh::team_pve::PhysicalDamage(npc->nTemplateID,data->m_nID))
        {
            m_SpellData.m_nAttrTable[satAttackType]=spatPhy;
            m_SpellData.m_nAttrTable[satJudgeType]=spjtPhy;
        }
    cqyh::wushuang::CreatedBullet(this,poCaster);
    cqyh::dragon::CreatedBullet(this,poCaster);
	if(!cqyh::dragon::IsEffectDamage(this))cqyh::archer::CaptureRapid(this, poCaster->GetObjID(), data->m_nID);

	m_dwCasterCharID = poCaster->GetObjID();
	m_nCasterLevel = poCaster->GetLevel();
	m_dwFromObjID = poFromObj == NULL ? 0 : poFromObj->GetObjID();

	m_poTarget = poTarget;

	m_pCasterLevel = CDataManager<ATTR_LEVEL>::GetInstance().GetData(MakeAttrKey(poCaster->GetLevel(), poCaster->GetClass()));
	LOG_PROCESS_ERROR(m_pCasterLevel);

	m_pTargetLevel = CDataManager<ATTR_LEVEL>::GetInstance().GetData(MakeAttrKey(poTarget->GetLevel(), poTarget->GetClass()));
	LOG_PROCESS_ERROR(m_pTargetLevel);

	if(exparam != NULL)
		memcpy(&m_ExParam, exparam, sizeof(m_ExParam));

	LOG_PROCESS_ERROR(m_SpellData.m_nAttrTable[satAttackType] > spatInvalid && m_SpellData.m_nAttrTable[satAttackType] < spatTotal);

	nRetCode = ApplyBulletNode(m_SpellData.m_nAttrTable[satOnCreateBullet], this, &m_ExParam);
	LOG_CHECK_ERROR(nRetCode >= 0);

	if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoOnBulletCreate, this);

	nMissRand = g_Random(0, RATE_MAX);

	{
		INT32 nRandEffectValue = g_Random(m_SpellData.m_nAttrTable[satEffectValue], m_SpellData.m_nAttrTable[satEffectValueMax]);
		INT32 nRandDefEffectValue = g_Random(m_SpellData.m_nAttrTable[satDefaultValue], m_SpellData.m_nAttrTable[satDefaultValueMax]);

		m_nSpellEffectValue = round_div(nRandEffectValue * (m_SpellData.m_nLevel + 1), 4) + nRandDefEffectValue;
	}

	nRetCode = ApplyBulletNode(m_SpellData.m_nAttrTable[satBeforeRoll], this, &m_ExParam);
	LOG_CHECK_ERROR(nRetCode >= 0);

	if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoBeforeRoll, this);

	LOG_PROCESS_ERROR(m_CreateFunc[m_eBulletType] != NULL);
	(this->*m_CreateFunc[m_eBulletType])(poCaster, poTarget);
	if(!cqyh::dragon::IsEffectDamage(this))cqyh::warrior::CapturePower(this);

	nRetCode = ApplyBulletNode(m_SpellData.m_nAttrTable[satAfterRoll], this, &m_ExParam);
	LOG_CHECK_ERROR(nRetCode >= 0);

	if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoAfterRollAsCaster, this);
	poTarget->TrigBulletEvent(meoAfterRollAsTarget, this);

	nRetCode = poTarget->PushBullet(this);
	PROCESS_ERROR(nRetCode);

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CBullet::OnCreate(CSpellInstance* poSpell, CCharacter* poCaster, CCharacter* poTarget, CSceneObject* poFromObj, BOOL bTargetLocked)
{
	INT32 nRetCode = 0;
	m_nStiffFrm = poSpell->GetStiffFrm();
	m_oSpellFlag = poSpell->GetFlagBits();
	m_nSpellSerial = poSpell->GetSpellSerial();

	poSpell->GetScanner().GetTargetPt(m_llTargetX, m_llTargetY, m_llTargetZ);

	nRetCode = _OnCreate(poSpell->GetData(), poSpell->GetExParam(), poCaster, poTarget, poFromObj);
	PROCESS_ERROR(nRetCode);

	if(m_oEffectFlag.CheckFlag(sfbNormal) || m_oEffectFlag.CheckFlag(sfbCrit))
	{
		poSpell->HitTarget(TRUE);

		if (poTarget->GetObjType() == otRole)
			poSpell->HitRole(TRUE);
	}

	m_bTargetLocked = bTargetLocked;


	if(!cqyh::dragon::IsEffectDamage(this))cqyh::mage::CaptureBullet(this,poSpell);
	poSpell->AddBullet(this);

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CBullet::OnCreate(CMissile* poMissile, const ExtraParam* exparam, CCharacter* poCaster, CCharacter* poTarget, CSceneObject* poFromObj, BOOL bTargetLocked)
{
	INT32 nRetCode = 0;

	m_bFromMissile = TRUE;

	m_nSpellSerial = poMissile->GetSpellSerial();

	nRetCode = _OnCreate(poMissile->GetSpellData(), exparam, poCaster, poTarget, poFromObj);
	LOG_PROCESS_ERROR(nRetCode);

	if(m_oEffectFlag.CheckFlag(sfbNormal) || m_oEffectFlag.CheckFlag(sfbCrit))
	{
		poMissile->HitTarget(TRUE);
	}

	m_bTargetLocked = bTargetLocked;


	if(!cqyh::dragon::IsEffectDamage(this))cqyh::mage::CaptureBullet(this,poMissile);
	poMissile->AddBullet(this);

	return TRUE;
Exit0:
	return FALSE;
}

void CBullet::_OnCreateDamage(CCharacter* poCaster, CCharacter* poTarget)
{
	INT32 eAttackType = m_SpellData.m_nAttrTable[satAttackType];
	INT32 eJudgeType = m_SpellData.m_nAttrTable[satJudgeType];

	LOG_PROCESS_ERROR(poCaster);
	LOG_PROCESS_ERROR(poTarget);
	LOG_PROCESS_ERROR(eAttackType > spatInvalid && eAttackType < spatTotal);
	LOG_PROCESS_ERROR(eJudgeType > spjtInvalid && eJudgeType < spjtTotal);

	{
		INT32 nLuck = poCaster->GetAttr(catLuck);

		INT32 nLuckRand1 = g_Random(0, LUCK_LIMIT + 1 - g_Min(nLuck, LUCK_LIMIT));
		INT32 nLuckRand2 = g_Random(0, LUCK_LIMIT + 1 - g_Max(-nLuck, 0));

		const INT32 sourceType = WsClassAttackPolicy::SourceType(
			poCaster->GetClass(), eAttackType, (poCaster->GetObjType() == otRole || poCaster->GetObjType() == otHero));
		INT32 nCharAtk = poCaster->GetAttr(s_AtkTable[sourceType]);
		INT32 nCharAtkMax = poCaster->GetAttr(s_MaxAtkTable[sourceType]);

		// Stab and Archery extend the original four attack types. Do not
		// index the old four-element correction array with either type.
		const INT32 inclusiveRange = (eAttackType == spatMag || eAttackType == spatTao) ? 1 : 0;
		INT32 nParamE = nCharAtkMax - nCharAtk + inclusiveRange;
		nParamE = nParamE >= 0 ? nParamE : 0;

		m_llAttackX = m_nSpellEffectValue + nCharAtk;

		if (nLuck >= 0)
		{
			if (nLuckRand1 == 0)
				m_llAttackX += nParamE;
			else
				m_llAttackX += g_Random(0, nParamE + 1);
		}
		else
		{
			if (nLuckRand2 != 0)
				m_llAttackX += g_Random(0, nParamE + 1);
		}

        // Use the WS level variables on the rolled magic attack before defense.
        // X1 normal = flat damage. Seal X1 = signed rate, X2 = waves, X3 = flat.
        if(GetSpellID()==2540 && poCaster->GetObjType()==otRole){
            if(GetSpellRuneSlot()==0)m_llAttackX+=m_ExParam.m_nX[0];
            else if(GetSpellRuneSlot()==1)
                m_llAttackX=(std::max)(INT64(0),m_llAttackX*(RATE_MAX+m_ExParam.m_nX[0])/RATE_MAX+m_ExParam.m_nX[2]);
        }
        // Optional diagnostics are restricted to our disposable probe accounts.
        const char* trace = std::getenv("CQYH_EQUIPMENT_TRACE");
        if (trace && std::strcmp(trace, "owned") == 0)
        {
            CRole* traceOwner = poCaster->GetObjType() == otRole ? static_cast<CRole*>(poCaster)
                : CGameWorld::GetInstance().FindRole(poCaster->GetHostID());
            const char* user = traceOwner ? traceOwner->GetUserName() : NULL;
            if (user && std::strncmp(user, "wsflow_", 7) == 0)
                INF("EquipmentMainAttr role=%u spell=%d declared=%d source=%d min=%d max=%d attack=%lld owner=%u",
                    poCaster->GetObjID(), GetSpellID(), eAttackType, sourceType, nCharAtk, nCharAtkMax, m_llAttackX, traceOwner->GetObjID());
        }

		if (poTarget->GetObjType() == otNpc && (m_SpellData.m_nAttrTable[satAttackType] == spatMag || m_SpellData.m_nAttrTable[satAttackType] == spatTao))
		{
			if (m_SpellData.m_nAttrTable[satAffectedByNpcParam])
			{
				LOG_PROCESS_ERROR(g_GWConfig.nDmgToNpcParam2 > 0);
				m_llAttackX = m_llAttackX * g_GWConfig.nDmgToNpcParam1 / g_GWConfig.nDmgToNpcParam2;
			}
		}
	}

	m_llAttackX=cqyh::wushuang::AttackValue(this,m_llAttackX);
	if(!poTarget->GetCCFlag().CheckFlag(cclInvincible))
		poTarget->GetThreatList().ModifyThreatValue(poCaster, 1);

	if(m_RollFunc[eJudgeType] != NULL)
		(this->*m_RollFunc[eJudgeType])(poCaster, poTarget);

	cqyh::wushuang::Dodge(this);
	PROCESS_ERROR(!m_oEffectFlag.CheckFlag(sfbDodge));

	if (g_Random(0, RATE_MAX) <= g_Max(0, poCaster->GetAttr(catCrit) - poTarget->GetAttr(catCritResist)))
	{
		m_oEffectFlag.SetFlag(sfbCrit);
	}
	else
		m_oEffectFlag.SetFlag(sfbNormal);


	return;
Exit0:
	return;
}

void CBullet::_OnCreateHeal(CCharacter* poCaster, CCharacter* poTarget)
{
	INT32 eAttackType = m_SpellData.m_nAttrTable[satAttackType];

	LOG_PROCESS_ERROR(poCaster);
	LOG_PROCESS_ERROR(poTarget);
	LOG_PROCESS_ERROR(eAttackType > spatInvalid && eAttackType < spatTotal);

	PROCESS_ERROR(poTarget->GetHp() < poTarget->GetAttr(catMaxHp));

	{
		INT32 nLuck = poCaster->GetAttr(catLuck);

		INT32 nCharAtk = poCaster->GetAttr(catTaoAtk);
		INT32 nCharAtkMax = poCaster->GetAttr(catMaxTaoAtk);

		INT32 nParamE = 2 * (nCharAtkMax - nCharAtk) + 1;
		nParamE = nParamE >= 0 ? nParamE : 0;

		m_llAttackX = m_nSpellEffectValue + 2 * nCharAtk;

		m_llAttackX = LuckGo(m_llAttackX, nLuck, nParamE);
	}

	m_oEffectFlag.SetFlag(sfbEmptyEffect);

	return;
Exit0:
	return;
}

void CBullet::Update(CCharacter* poTarget, INT32 nFrm)
{
	PROCESS_ERROR(!m_bRemoveFlag);
	LOG_PROCESS_ERROR(poTarget);

	if(!poTarget->IsDead())
	{
		if (nFrm < m_dwTimeupFrm)
			return;

		OnTimeup(poTarget, nFrm);
	}

Exit0:
	SetRemoveFlag(TRUE);
	return;
}

void CBullet::UnInit(void)
{
    cqyh::wushuang::ResetBullet(this);
    cqyh::dragon::ResetBullet(this);
	cqyh::mage::ResetBullet(this);
	cqyh::warrior::ResetBullet(this);
	cqyh::archer::ResetRapid(this);
	memset(&m_SpellData, 0, sizeof(m_SpellData));
	m_poTarget = NULL;

	CGameWorld::GetInstance().DelBullet(this);
}

void CBullet::OnTimeup(CCharacter* poTarget, INT32 nFrm)
{
	INT32 nRetCode = 0;

	if(poTarget->IsDead())
		return;

	if(poTarget->GetCCFlag().CheckFlag(cclInvincible))
	{
		m_oEffectFlag.ResetFlag();
		m_oEffectFlag.SetFlag(sfbImmune);
	}

	CCharacter* poCaster = CGameWorld::GetInstance().FindValidCharacter(m_dwCasterCharID);
	LOG_PROCESS_ERROR(poCaster);
	if(cqyh::spear::SteedImmune(poTarget,poCaster,GetSpellID()))return;
	if(m_eBulletType == betDamage && !cqyh::sorcerer_clone::DamageAllowed(poCaster,poTarget))
		return;

	if (!m_oEffectFlag.CheckFlag(sfbMiss) && !m_oEffectFlag.CheckFlag(sfbDodge) && !m_oEffectFlag.CheckFlag(sfbImmune))
	{
		nRetCode = ApplyBulletNode(m_SpellData.m_nAttrTable[satBeforeEffect], this, &m_ExParam);
		LOG_CHECK_ERROR(nRetCode >= 0);
		if(!cqyh::dragon::IsEffectDamage(this))cqyh::warrior::BeforeDamage(this);
		if(!cqyh::excellent::IsCopy(this))cqyh::mage::BeforeDamage(this);
        cqyh::excellent::BeforeDamage(this);

		if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoOnBulletHitAsCaster, this);
		poTarget->TrigBulletEvent(meoOnBulletHitAsTarget, this);
		cqyh::rogue_smoke::BeforeDamage(this);
		if (GetSpellID() == 2041 && poCaster->GetObjType() == otRole && !cqyh::dragon::IsEffectDamage(this))
		{
			CSpell* assault = poCaster->GetSpellBook().GetMainSpell(2048);
			if (assault && assault->GetRuneSlot() == 4
				&& g_Random(RATE_MAX) < assault->GetExParam()->m_nX[1])
			{
				// Ethereal: existing rankX2 chance, reference two-second
				// reduction, only Assault and its authored group4 cooldown.
				INT32 reduction = -CONVERT_TIME(2000);
				poCaster->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL, 2048), reduction);
				for (INT32 i=0; i<assault->GetData()->m_nCdGrpCount; ++i)
					if (assault->GetData()->m_CdGrp[i].m_nCdGrpID == 4)
						poCaster->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP, 4), reduction);
			}
		}

		m_nThreatValue = m_llAttackX * m_SpellData.m_nAttrTable[satThreatPct] / RATE_MAX + m_SpellData.m_nAttrTable[satThreatValue];
		m_nThreatValue = m_nThreatValue <= m_SpellData.m_nAttrTable[satThreatMax] ? m_nThreatValue : m_SpellData.m_nAttrTable[satThreatMax];

		LOG_PROCESS_ERROR(m_TimeupFunc[m_eBulletType] != NULL);
		(this->*m_TimeupFunc[m_eBulletType])(poTarget, poCaster, nFrm);

		nRetCode = ApplyBulletNode(m_SpellData.m_nAttrTable[satAfterEffect], this, &m_ExParam);
		LOG_CHECK_ERROR(nRetCode >= 0);

		if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoAfterDamageAsCaster, this);
		poTarget->TrigBulletEvent(meoAfterDamageAsTarget, this);

		LOG_PROCESS_ERROR(m_AfterEffectFunc[m_eBulletType] != NULL);
		(this->*m_AfterEffectFunc[m_eBulletType])(poTarget, poCaster, nFrm);
	}



	if(m_eBulletType==betDamage&&!m_oEffectFlag.CheckFlag(sfbMiss)&&!m_oEffectFlag.CheckFlag(sfbDodge)&&!m_oEffectFlag.CheckFlag(sfbImmune))
        cqyh::team_pve::Damage(poCaster,poTarget,GetSpellID(),m_SpellData.m_nAttrTable[satAttackType],m_nTargetHpChangeValue);
    m_nParam1 = m_nTargetHpChangeValue;

	if(!m_oEffectFlag.CheckFlag(sfbMiss))
	{
		poTarget->TrigBulletEvent(meoBeforeApplyDamageAsTarget, this);
		cqyh::taoist::BeforeApplyDamage(this);
		const INT32 hpBeforeDamage = poTarget->GetHp();
		// Apply one combined HP change. Keep the base combat number separate from the cut.
#ifndef _ROBOT
        const int cut=m_eBulletType==betDamage&&!m_oEffectFlag.CheckFlag(sfbDodge)&&!m_oEffectFlag.CheckFlag(sfbImmune)&&!cqyh::excellent::IsCopy(this)
            ?cqyh::monster_cut::Extra(poCaster,poTarget,m_nTargetHpChangeValue,hpBeforeDamage):0;
        poTarget->ChangeHp(m_nTargetHpChangeValue-cut,cdrSpell);
        // OnHurt predicts a lethal hit before monster cut is added. A spell death
        // relies on the hit-result flag to play the dying animation.
        if(cut>0 && poTarget->IsDead() && poTarget->GetHp()<=0 && poTarget->GetMoveState()==CMS_DIE)
            m_oEffectFlag.SetFlag(sfbDead);
        if(cut>0)cqyh::monster_cut::Show(static_cast<CRole*>(poCaster),poTarget->GetObjID(),
            (std::min)(cut,hpBeforeDamage+m_nTargetHpChangeValue-poTarget->GetHp()));
#else
        poTarget->ChangeHp(m_nTargetHpChangeValue, cdrSpell);
#endif
        if(m_eBulletType==betDamage)if(!cqyh::excellent::IsCopy(this))cqyh::appearance::AppliedDamage(this,hpBeforeDamage-poTarget->GetHp());
        if(m_eBulletType==betDamage&&poCaster->GetObjType()==otRole&&hpBeforeDamage>poTarget->GetHp())if(!cqyh::excellent::IsCopy(this))static_cast<CRole*>(poCaster)->GetItemBag()->WargearHitRecovery();
        if(m_eBulletType==betDamage&&poTarget->GetObjType()==otRole)cqyh::f12::OnDamage(static_cast<CRole*>(poTarget),poCaster,hpBeforeDamage-poTarget->GetHp());
        if(m_eBulletType==betDamage&&poCaster->GetObjType()==otRole)static_cast<CRole*>(poCaster)->GetWsTalent().Applied(static_cast<CRole*>(poCaster),this,hpBeforeDamage-poTarget->GetHp(),hpBeforeDamage>0&&poTarget->IsDead());
        cqyh::dragon::AfterHit(this,hpBeforeDamage-poTarget->GetHp());
        cqyh::excellent::AfterHit(this,hpBeforeDamage-poTarget->GetHp());
        if(m_eBulletType==betDamage)cqyh::wushuang::AfterHit(this,hpBeforeDamage-poTarget->GetHp());
        if(m_eBulletType==betDamage)cqyh::wushuang_sword::Applied(this,poCaster,hpBeforeDamage-poTarget->GetHp());
        if(m_eBulletType==betDamage&&poCaster->GetObjType()==otRole&&!cqyh::excellent::IsCopy(this))cqyh::equipment_extra::Applied(static_cast<CRole*>(poCaster),this,hpBeforeDamage-poTarget->GetHp(),hpBeforeDamage>0&&poTarget->IsDead());
		if(m_eBulletType==betDamage)
			if(!cqyh::excellent::IsCopy(this))cqyh::spear::DamageApplied(poCaster,poTarget,hpBeforeDamage-poTarget->GetHp(),true);
		if(m_eBulletType==betDamage && hpBeforeDamage>0 && poTarget->GetHp()<=0 && poTarget->IsDead())
		{
			cqyh::rogue_kill::OnLethalDamage(this);
			cqyh::spear::OnLethalDamage(this);
		}
		if (m_eBulletType == betDamage && poTarget->GetHp() < hpBeforeDamage)
			if(!cqyh::excellent::IsCopy(this)){cqyh::strengthen::Applied(poCaster,poTarget,this);cqyh::sorcerer_summon::OnDamage(this, poTarget);}
	}

	// MoonDemon post-hit effects and actual-death poison snapshots.
	if(!cqyh::excellent::IsCopy(this))cqyh::taoist::AfterDamage(this);
	if(!cqyh::dragon::IsEffectDamage(this))cqyh::warrior::Resolved(this);
	if(!cqyh::excellent::IsCopy(this))cqyh::mage::Resolved(this);
	if(!cqyh::excellent::IsCopy(this))cqyh::mount::Resolved(this);
	if(poTarget->GetMoveState() != CMS_DIE)
		m_oEffectFlag.ClearFlag(sfbDead);

#ifndef _ROBOT
	nRetCode = CCliMessageHandler::GetInstance().DoCharSpellEffect(poTarget, this);
	LOG_CHECK_ERROR(nRetCode);

	if(poCaster->GetObjType() == otRole)
	{
		CRole* poRole = static_cast<CRole*>(poCaster);

		CItemBag* poBag = poRole->GetItemBag();
		LOG_PROCESS_ERROR(poBag);

		if (IsPhysicalSpellAttack(m_SpellData.m_nAttrTable[satAttackType]))
			poBag->OnPhyAttack();

		//nRetCode = CCliMessageHandler::GetInstance().DoDLSpellEffect((CRole*)poCaster, GetSpellID(), GetSpellLevel(), GetSpellRuneSlot(), poTarget->GetObjID(), m_nSpellSerial, m_nParam1, m_nParam2, m_oEffectFlag.GetFlag());
		LOG_CHECK_ERROR(nRetCode);
	}

#endif  // _ROBOT


Exit0:
	return;
}

void CBullet::_OnTimeupDamage(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{
	const ATTR_LEVEL* pLevel = NULL;

	// damage type modification:
	INT32 eAttackType = GetSpellAttr(satAttackType);
	LOG_PROCESS_ERROR(eAttackType > spatInvalid && eAttackType < spatTotal);

	{
		INT64 llG1 = g_Max(poTarget->GetAttr(s_MaxDefTable[eAttackType]) - poCaster->GetAttr(s_AntiDefTable[eAttackType]), 0);
		INT64 llDef = llG1 - poTarget->GetAttr(s_DefTable[eAttackType]);
		if (llDef >= 0)
			llDef = g_Random(0, llDef + 1) + poTarget->GetAttr(s_DefTable[eAttackType]);
		else
			llDef = g_Random(0, g_Abs(llDef) + 1) + llG1;

		if (m_SpellData.m_nAttrTable[satIgnoreDefense])
			llDef = 0;
		llDef = cqyh::mount::Defense(poCaster,llDef);
        if(eAttackType==spatPhy||eAttackType==spatStab||eAttackType==spatArchery)llDef=(std::max)(INT64(0),llDef-cqyh::strengthen::ArmorLoss(poTarget));
        llDef=(std::max)(INT64(0),llDef-cqyh::excellent::ArmorPenetration(this));
        llDef=cqyh::wushuang::Defense(this,static_cast<int>((std::min)(llDef,INT64(2147483647))));
        if(poCaster->GetObjType()==otRole&&!cqyh::excellent::IsCopy(this)){const int bp=cqyh::equipment_extra::ArmorPenetration(static_cast<CRole*>(poCaster),eAttackType);llDef=llDef*(10000-std::clamp(bp,0,10000))/10000;}

		m_llEffectValue = g_Max<INT64>(m_llAttackX - llDef, 0);

		if(!cqyh::excellent::IsCopy(this)){
        int mountHoly = poTarget->GetSpecies()==spcUndead?g_Max(0,poCaster->GetAttr(catHolyDmg)-cqyh::spear::HolyMax(poCaster)):0;
		// WS maximum Holy damage is a random extra hit against any target;
		// native catHolyDmg historically means fixed undead-only damage.
		// Separate these authored spear buffs without remapping unrelated32.
		if(const int holy=cqyh::spear::HolyMax(poCaster))
			mountHoly += g_Random(holy+1)/(GetSpellAttr(satMaxTargetCount)>1?4:1);
        m_llEffectValue += cqyh::wushuang::HolyComponent(poCaster,poTarget,cqyh::excellent::HolyComponent(poCaster,poTarget,mountHoly));
		cqyh::taoist::AddHolyDamage(this);
        cqyh::mount::Outgoing(this);
        if(poCaster->GetObjType()==otRole)static_cast<CRole*>(poCaster)->GetWsTalent().Outgoing(static_cast<CRole*>(poCaster),this);
        cqyh::appearance::Outgoing(this);

        }
		poTarget->SetLastCasterID(poCaster->GetObjID());

		if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoAfterApplyDefenceAsCaster, this);
		poTarget->TrigBulletEvent(meoAfterApplyDefenceAsTarget, this);
		if(!cqyh::excellent::IsCopy(this)){cqyh::rogue_poison::AfterDefense(this);cqyh::rogue_strengthen::AfterDefense(this);cqyh::spear::Outgoing(this);}

		if (m_oEffectFlag.CheckFlag(sfbCrit))
		{
			m_llEffectValue += g_Max(poCaster->GetAttr(catCritDmg) - poTarget->GetAttr(catCritDmgResist), 0);
		}

		if(!cqyh::excellent::IsCopy(this))poCaster->TrigBulletEvent(meoBeforeDamageEnhancedAsCaster, this);
		poTarget->TrigBulletEvent(meoBeforeDamageEnhancedAsTarget, this);

		m_llEffectValue = m_llEffectValue * (RATE_MAX + poTarget->GetAttr(catHurtEnhanced)) * (RATE_MAX + poCaster->GetAttr(catDmgEnhance)) * (RATE_MAX - cqyh::mount::Resistance(poCaster,poTarget->GetAttr(catDmgResist))) / RATE_MAX / RATE_MAX / RATE_MAX;
	}

	cqyh::spear::Incoming(this);
	cqyh::warrior::Incoming(this);
	cqyh::mount::Incoming(this);
	if(!cqyh::excellent::IsCopy(this)){m_llEffectValue = cqyh::archer::ScaleRapid(this, m_llEffectValue);cqyh::taoist::AdjustDamage(this);}
    if(poTarget->GetObjType()==otRole)static_cast<CRole*>(poTarget)->GetWsTalent().Incoming(static_cast<CRole*>(poTarget),this);
	cqyh::archer::ResetRapid(this);
    if(poCaster->GetObjType()==otRole && m_llEffectValue>0&&!cqyh::excellent::IsCopy(this)){
        auto* bag=static_cast<CRole*>(poCaster)->GetItemBag();
        if(poTarget->GetObjType()==otNpc && poCaster->GetScene() && poCaster->GetScene()->GetSceneTempID()==104){
            const auto* data=static_cast<CNpc*>(poTarget)->GetNpcData();
            if(data&&(data->nTemplateID==2793||data->nTemplateID==2794||data->nTemplateID==2795||data->nTemplateID==2798)){
                const int pct=poCaster->GetFirstAura(43343)?20:poCaster->GetFirstAura(43342)?10:poCaster->GetFirstAura(43341)?5:0;
                m_llEffectValue+=m_llEffectValue*pct/100;
            }
        }
        const int extra=bag->WargearFlatDamage();if(extra>0){m_llEffectValue+=extra;bag->ConsumeWargearDur(1);}
    }
    cqyh::wushuang::Outgoing(this);
    cqyh::dragon::Outgoing(this);
    cqyh::excellent::Outgoing(this);
    cqyh::rift::ResolveDamage(this);
    cqyh::dragon::Incoming(this);
    cqyh::excellent::Incoming(this);
	cqyh::appearance::Incoming(this);
    cqyh::wushuang::Incoming(this);
    cqyh::strengthen::Shield(poTarget,this);
	poTarget->GetThreatList().ModifyThreatValue(poCaster, m_nThreatValue);

	if (poCaster->GetFlag().CheckFlag(cfDamageStatistics))
	{
		poCaster->IncDamageStatCount();
		poCaster->IncTotalDamage(m_llEffectValue);
	}
Exit0:
	return;
}

void CBullet::_OnTimeupHeal(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{
	m_llEffectValue = m_llAttackX;
    cqyh::dragon::Healing(this);
    cqyh::excellent::Healing(this);

//lcl
//	CThreatList& ThreatList = poTarget->GetThreatList();
//	ThreatList.ModifyChainThreatValue(poCaster, m_nThreatValue);
}

void CBullet::_AfterDamageEffectProcess(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{
    INT32 nAbsorbValue = 0;
	INT32 nRetCode = 0;

	// damage absorb process;
	nAbsorbValue = poTarget->GetRemainAbsorb();

	if(m_llEffectValue <= nAbsorbValue)
	{
		nAbsorbValue -= m_llEffectValue;
		m_nTargetHpChangeValue = 0;
	}
	else
	{
		m_nTargetHpChangeValue = m_llEffectValue - nAbsorbValue;
		nAbsorbValue = 0;
	}

	poTarget->SetDamageAbsorb(nAbsorbValue);

	// combat stat begin
	poCaster->IncCombatStat(escsTotalDamage, m_nTargetHpChangeValue);

	if(m_oEffectFlag.CheckFlag(sfbCrit))
	{
		if(IsPhysicalSpellAttack(m_SpellData.m_nAttrTable[satAttackType]))
			poCaster->IncCombatStat(escsPhyAtkCritCount, 1);
		else if(m_SpellData.m_nAttrTable[satAttackType] == spatMag)
			poCaster->IncCombatStat(escsMagAtkCritCount, 1);
	}
	// combat stat end

	{
		CRole* poCasterRole = NULL;
		CRole* poTargetRole = NULL;

		if (poCaster->GetHostID() != 0)
		{
			if (GetTypeFromID(poCaster->GetHostID()) == otRole)
				poCasterRole = CGameWorld::GetInstance().FindValidRole(poCaster->GetHostID());
		}
		else if (poCaster->GetObjType() == otRole)
		{
			poCasterRole = (CRole*)poCaster;
		}

		if (poTarget->GetHostID() != 0)
		{
			if (GetTypeFromID(poTarget->GetHostID()) == otRole)
				poTargetRole = CGameWorld::GetInstance().FindValidRole(poTarget->GetHostID());
		}
		else if (poTarget->GetObjType() == otRole)
		{
			poTargetRole = (CRole*)poTarget;
		}

		if (poCasterRole && poTargetRole)
		{
			BOOL bIsHostileGuild = FALSE;

			if (poCasterRole->GetGuildID() != INVALID_OBJECT_ID && poTargetRole->GetGuildID() != INVALID_OBJECT_ID &&
				CGuildMgr::GetInstance().IsHostile(poCasterRole->GetGuildID(), poTargetRole->GetGuildID()))
			{
				bIsHostileGuild = TRUE;
			}

			if (poCasterRole != poTargetRole && !poCasterRole->IsRedName() && !poTargetRole->IsRedName() && !bIsHostileGuild &&
				!poTargetRole->IsGreyName() && poTargetRole->GetGrid() && poTargetRole->GetGrid()->uPkType != gptFree)
			{
				poCasterRole->SetGreyName();
			}
		}
	}

	m_nStiffRandomNum = g_Random(0, RATE_MAX);

	poTarget->OnHurt(poCaster, this, m_nTargetHpChangeValue);

	if(m_nStiffFrm > 0)
	{
		INT32 nDirection = g_GetDirection(poCaster->GetX(), poCaster->GetY(), poTarget->GetX(), poTarget->GetY());
		nRetCode = poTarget->Stiff(TRUE, m_nStiffFrm, nDirection);
		LOG_CHECK_ERROR(nRetCode);
	}

	m_nTargetHpChangeValue = -m_nTargetHpChangeValue;
	return;
}

void CBullet::_AfterHealEffectProcess(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{
	if (poTarget->GetObjType() != otNpc || ((CNpc*)poTarget)->GetPetType() != 0)
	{
		poTarget->ChangeTotalSpellHpCure(m_llEffectValue);
		poCaster->IncCombatStat(escsTotalHeal, m_llEffectValue);
	}
}

void CBullet::_OnCreateNone(CCharacter* poCaster, CCharacter* poTarget)
{
	m_oEffectFlag.SetFlag(sfbEmptyEffect);
}

void CBullet::_OnTimeupNone(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{
	poTarget->GetThreatList().ModifyThreatValue(poCaster, m_SpellData.m_nAttrTable[satThreatValue]);
}

void CBullet::_AfterNoneEffectProcess(CCharacter* poTarget, CCharacter* poCaster, INT32 nFrm)
{

}

void CBullet::_OnRollPhy(CCharacter* poCaster, CCharacter* poTarget)
{
    if(poCaster->GetObjType()==otRole){const int bonus=static_cast<CRole*>(poCaster)->GetItemBag()->WargearHitBonus();if(bonus>0&&g_Random(RATE_MAX)<bonus)return;}
	// Precision/Judgment only promises a hit against ordinary wild NPCs.
	// Keep player, elite, boss and summoned-target evasion unchanged.
	CSpell* precision=cqyh::rogue::Learned(poCaster,1534);
	if(precision && precision->GetRuneSlot()==1
		&& cqyh::class_skill::HasMonsterFamily(poTarget,0,true)
		&& cqyh::class_skill::NpcQuality(poTarget)<6)return;
	if (g_Random(poTarget->GetAttr(catAgility)) >= cqyh::spear::Accurate(poCaster,poTarget,poCaster->GetAttr(catAccurate)))
		m_oEffectFlag.SetFlag(sfbDodge);
}

void CBullet::_OnRollMag(CCharacter* poCaster, CCharacter* poTarget)
{
	const INT32 hit = cqyh::sorcerer::InfusionMagicHit(poCaster)+(poCaster->GetObjType()==otRole?static_cast<CRole*>(poCaster)->GetItemBag()->WargearHitBonus():0)+cqyh::appearance::MagicHit(poCaster)+cqyh::dragon::MagicHitBonus(poCaster)+(poCaster->GetObjType()==otRole?cqyh::equipment_extra::MagicAccurate(static_cast<CRole*>(poCaster)):0);
	const INT32 dodge = poTarget->GetAttr(catMagDodge) - hit;
	// Preserve the exact original comparison when no reconstructed status
	// contributes; a positive hit bonus can reduce evasion to zero.
	if (hit == 0 ? g_Random(RATE_MAX) <= dodge : (dodge > 0 && g_Random(RATE_MAX) <= dodge))
		m_oEffectFlag.SetFlag(sfbDodge);
}

//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

CRoundTable::CRoundTable(void)
{
	m_nMaxRate = 0;
	m_nRate = 0;
	m_nNodeCount = 0;
	m_nDefaultKey = 0;
	memset(&m_Nodes, 0, sizeof(m_Nodes));
}

BOOL CRoundTable::AddNode(INT32 nKey, INT32 nRate)
{
	LOG_PROCESS_ERROR(m_nNodeCount < MAX_TABLE_NODES);
	//PROCESS_ERROR(m_nRate + nRate <= m_nMaxRate);
	if(nRate == 0)
		return TRUE;

	nRate = m_nRate + nRate >= m_nMaxRate ? m_nMaxRate - m_nRate : nRate;

	m_Nodes[m_nNodeCount].nNodeKey = nKey;
	m_Nodes[m_nNodeCount].nMin = m_nRate;
	m_Nodes[m_nNodeCount].nMax = m_nRate + nRate - 1;

	m_nRate = m_nRate + nRate;
	m_nNodeCount++;

	return TRUE;
Exit0:
	return FALSE;
}

INT32 CRoundTable::Roll(void)
{
	INT32 nRand = g_Random(m_nMaxRate);

	for(INT32 i = 0; i < m_nNodeCount; i++)
	{
		if(nRand >= m_Nodes[i].nMin && nRand <= m_Nodes[i].nMax)
			return m_Nodes[i].nNodeKey;
	}

	return m_nDefaultKey;
}

void CRoundTable::Init(INT32 nRate, INT32 nDefaultKey)
{
	m_nMaxRate = nRate;
	m_nDefaultKey = nDefaultKey;
}

