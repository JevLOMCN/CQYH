#include "stdafx.h"
#include "ws_sabac_storage_policy.h"
#include "c2m_message.h"
#include "external_message_handler.h"

#include "time_ex.h"
#include "zlib.h"

#include "server_config.h"
#include "trie.h"
#include "censored_word_list.h"
#include "statis_info.h"
#include "game_world_config.h"
#include "role_db_def.h"

#include "gateserver.h"
#include "ws_protocol.h"
#include "ws_connection.h"
#include "ws_mount_protocol.h"
#include "ws_privilege_protocol.h"
#include "gameworld/ws_f12_settings.h"
#include "chat_def.h"
#include "error_def.h"
#include "ws_inventory_protocol.h"
#include "gt_session_mgr.h"
#include "internal_message_handler.h"
#include "c2g_message.h"
#include "g2c_message.h"
#include "c2m_message.h"
#include "m2c_message.h"
#include "c2t_message.h"
#include "t2c_message.h"
#include "external_message_size.h"

#include "utf8.h"
#include <time.h>
#include <atomic>

#define MAX_WHITE_LIST_SIZE				(1000)
#define MAX_MESSAGE_SIZE_BUFFER_SIZE	(1024)

using namespace ExternalMessage;

// Bounded inspect metadata, enough to distinguish a client not sending from
// server response suppression. Never log character names, tickets or item data.
static void TraceWsInspect(const unsigned char* p,size_t size,bool outbound,UINT32 session)
{
    if(size<6)return;
    const unsigned id=p[0]|(unsigned(p[1])<<8);
    if((!outbound&&id!=20&&id!=515&&id!=513)||
       (outbound&&id!=34&&id!=35&&id!=513))return;
    const size_t offset=outbound&&(id==34||id==35)?4:2;
    if(size<offset+4)return;
    static std::atomic<unsigned> budget{128};
    auto left=budget.load(std::memory_order_relaxed);
    while(left&&!budget.compare_exchange_weak(left,left-1,std::memory_order_relaxed)){}
    if(!left)return;
    UINT32 target=0;memcpy(&target,p+offset,4);
    INF("WS inspect %s session=%08X id=%u target=%u size=%u equipment=%u",
        outbound?"S2C":"C2S",session,id,target,unsigned(size),outbound&&id==35&&size>=41?unsigned(p[40]):0);
}

// Opt-in, bounded diagnostics of movement metadata only (never login payloads).
static void TraceWsMovement(const unsigned char* p, size_t size, bool outbound, UINT32 session)
{
#ifdef _WIN32
    static const bool enabled=GetPrivateProfileIntA("WS","TraceMovement",0,".\\ws-compat.ini")!=0;
#else
    static const bool enabled=false;
#endif
    static std::atomic<unsigned> budget{96};
    static std::atomic<unsigned> objectBudget{96};
    if(enabled&&size>=2) {
        auto read=[&](size_t offset,unsigned bytes)->UINT32 {UINT32 v=0; if(offset+bytes<=size)for(unsigned i=0;i<bytes;++i)v|=UINT32(p[offset+i])<<(8*i);return v;};
        auto id=read(0,2);
        if((!outbound&&(id==19||id==22))||(outbound&&(id==60||id==62||id==65))) {
            auto left=objectBudget.load(std::memory_order_relaxed);
            while(left&&!objectBudget.compare_exchange_weak(left,left-1,std::memory_order_relaxed)){}
            if(left)INF("WS object %s session=%08X id=%u size=%u object=%08X fields=%u,%u,%u,%u",
                outbound?"S2C":"C2S",session,id,unsigned(size),read(id==60?3:2,4),
                read(6,2),read(8,2),read(10,2),read(12,2));
        }
    }
    if(!enabled||budget.load(std::memory_order_relaxed)==0||size<2)return;
    auto take=[&] {auto left=budget.load(std::memory_order_relaxed);
        while(left&&!budget.compare_exchange_weak(left,left-1,std::memory_order_relaxed)){}
        return left!=0;};
    auto word=[&](size_t offset)->unsigned {return offset+2<=size ? p[offset]|(unsigned(p[offset+1])<<8):0;};
    const auto id=word(0);
    if(!outbound&&(id==14||id==17||id==18||id==40)) {
        if(take())INF("WS move C2S session=%08X id=%u size=%u words=%u,%u,%u,%u",session,id,unsigned(size),word(2),word(4),word(6),word(8));
    } else if(outbound&&(id==46||id==47||id==48||id==105)) {
        if(take())INF("WS move S2C session=%08X id=%u size=%u meta=%u,%u,%u,%u",session,id,unsigned(size),word(6),word(8),word(10),word(12));
    }
}

INT32 s_nDownMsgCount[max_message_count] = { 0 };
INT32 s_nDownMsgSize[max_message_count] = { 0 };
INT32 s_nUpMsgCount[max_message_count] = { 0 };
INT32 s_nUpMsgSize[max_message_count] = { 0 };

static unsigned char s_MessageSizeBuffer[MAX_MESSAGE_SIZE_BUFFER_SIZE];
static INT32 s_nMessageSizeBufferSize = MAX_MESSAGE_SIZE_BUFFER_SIZE;

CExternalMessageHandler CExternalMessageHandler::ms_Instance;

void CExternalMessageHandler::OnAccepted(ISocketAcceptor* pSocketAcceptor, ISocketSession* pSocketSession)
{
	INT32 nResult = errLoginUnknownError;
	INT32 nRetCode = 0;
	CLIENT_SESSION* pSession = NULL;
	UINT32 dwAddr;
	UINT16 wPort;
	struct in_addr addr;

	PROCESS_ERROR_RET_CODE(
		CGateServer::GetInstance().IsWsAcceptor(pSocketAcceptor) || CGTSessionMgr::GetInstance().GetServerState() == sgsAllReady,
		errLoginServerNotReady);

	pSession = CGTSessionMgr::GetInstance().NewClientSession();
	LOG_PROCESS_ERROR(pSession);

	pSocketSession->SetUserData(pSession);

	pSession->pSocketSession = pSocketSession;
    pSession->bWushuang = CGateServer::GetInstance().IsWsAcceptor(pSocketAcceptor);
	pSession->byShutDownType = csdtClient;
	pSession->byServerGroup = 0;
	pSession->bAdult = TRUE;
	pSession->eState = cssUnAuthed;
	pSession->dwGSSessionID = 0xFFFF;
	pSession->szOASessionID[0] = 0;
	pSession->szPGT[0] = 0;
	pSession->szUserName[0] = 0;
	pSession->wClientPort = 0;
	pSession->bIpWhiteList = FALSE;
	pSession->bUserWhiteList = FALSE;
	pSession->byEncryptCode = 0;
	pSession->byRoleCount = 0;
	pSession->dwClientIp = 0;
	pSession->qwTimer = GetTickCountEx() + g_ServerConfig.GT.nLoginAuthTimeout;

	nRetCode = pSocketSession->GetRemoteAddress(dwAddr, wPort);
	LOG_CHECK_ERROR(nRetCode);
	addr.s_addr = dwAddr;

	for (INT32 nIndex = 1; nIndex < sizeof(g_ServerConfig.Common.IpWhiteList) / sizeof(g_ServerConfig.Common.IpWhiteList[0]); nIndex++)
	{
		if (g_ServerConfig.Common.IpWhiteList[nIndex].szIP[0] == 0)
			break;

		UINT32 dwWhiteAddr = inet_addr(g_ServerConfig.Common.IpWhiteList[nIndex].szIP);
		if (dwWhiteAddr == INADDR_NONE)
			break;
		UINT32 dwWhiteMask = inet_addr(g_ServerConfig.Common.IpWhiteList[nIndex].szMask);

		if ((dwWhiteAddr & dwWhiteMask) == (dwAddr & dwWhiteMask))
		{
			pSession->bIpWhiteList = TRUE;
			break;
		}
	}

	INF("session ptr<%08X>, session <%08X> connected from %s:%d, total %d", (INT32)pSession, pSession->dwSessionID, inet_ntoa(addr), wPort,
		CGTSessionMgr::GetInstance().GetClientSessionCount());

	GT_SYS_LOG_SUCCESS(pSession);

	return;
Exit0:

	if (pSession)
		GT_SYS_LOG_ERROR(pSession);

	if (pSocketSession)
	{
		T2C_ERROR_NOTIFY* pMsg = (T2C_ERROR_NOTIFY*)m_pPacketAllocator->Alloc(sizeof(T2C_ERROR_NOTIFY));
		if (pMsg)
		{
			pMsg->wMsg = t2c_error_notify;
			pMsg->nErrCode = nResult;
			pMsg->nParam1 = pMsg->nParam2 = 0;

			nRetCode = pSocketSession->Send((PACKET_BUFFER*)pMsg, sizeof(T2C_ERROR_NOTIFY), 0);
			LOG_CHECK_ERROR(nRetCode == sizeof(T2C_ERROR_NOTIFY));
			if (sizeof(T2C_ERROR_NOTIFY) != nRetCode)
			{
				m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
			}
		}
	}

	if (pSocketSession)
		pSocketSession->Close();

	return;
}

void CExternalMessageHandler::OnConnected(ISocketSession* pSocketSession)
{
	LOG_PROCESS_ERROR(FALSE);

Exit0:
	if (pSocketSession)
		pSocketSession->Close();

	return;
}

void CExternalMessageHandler::OnRecv(ISocketSession* pSocketSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
    bool restoreProtection = false;
	CLIENT_SESSION* pSession = NULL;
	ExternalMessage::MESSAGE_HEADER* pHeader = (ExternalMessage::MESSAGE_HEADER*)pPacketBuffer;

	g_ChangeStatisInfo(statExternalNetflowIncome, (INT32)dwSize);
	g_ChangeStatisInfo(statExternalPacketIncome, 1);

    // Status is served on the game listener and reports actual core/group readiness.
    // It is explicitly plaintext and never consumes a login ticket.
    if(pSocketSession && dwSize==2 && pHeader->wMsg==1013) {
        auto* ws=static_cast<CLIENT_SESSION*>(pSocketSession->GetUserData());
        if(ws && ws->bWushuang) {
            const auto ready=CGTSessionMgr::GetInstance().GetServerState()==sgsAllReady;
            const auto state=ready ? (CGTSessionMgr::GetInstance().IsOpened(cqyh::ws::Config().group) ? 1 : 2) : 0;
            const auto count=CGTSessionMgr::GetInstance().GetClientSessionCount();
            const auto status=cqyh::ws::EncodeStatus(static_cast<UINT8>(state),count>0 ? count-1 : 0);
            auto* wire=m_pPacketAllocator->Alloc(8);
            if(wire) {
                memcpy(wire,status.bytes.data(),8);
                if(pSocketSession->Send(wire,8,0)!=8) m_pPacketAllocator->Free(wire);
            }
            m_pPacketAllocator->Free(pPacketBuffer);return;
        }
    }
    if(CGTSessionMgr::GetInstance().GetServerState()!=sgsAllReady) {
        m_pPacketAllocator->Free(pPacketBuffer);
        if(pSocketSession) pSocketSession->Close();
        return;
    }

	LOG_PROCESS_ERROR(pSocketSession);
	LOG_PROCESS_ERROR(pPacketBuffer);
	LOG_PROCESS_ERROR(dwSize > 0);

	pSession = (CLIENT_SESSION*)pSocketSession->GetUserData();
	LOG_PROCESS_ERROR(pSession);

	// Decrypt
	if (pSession->byEncryptCode)
	{
		for (INT32 nIndex = sizeof(FLEX_MESSAGE_HEADER); nIndex < dwSize; nIndex++)
		{
			pPacketBuffer[nIndex] = pPacketBuffer[nIndex] ^ pSession->byEncryptCode;
		}
	}

    if(pSession->bWushuang) {
        if(pHeader->wMsg == 1001) {
            const bool accepted = OnWsLogin(pSession, pPacketBuffer, dwSize) != FALSE;
            m_pPacketAllocator->Free(pPacketBuffer);
            if(!accepted) pSocketSession->Close();
            return;
        }
        if(pHeader->wMsg == cqyh::ws::CurrentMountProfileRequest) {
            if(dwSize==2 && pSession->eState==cssRoleOperating)
                cqyh::ws::EnableCurrentMountProfile(pSession->dwSessionID);
            m_pPacketAllocator->Free(pPacketBuffer);
            return;
        }
        if(pHeader->wMsg != 1006 && pHeader->wMsg != 1007) {
            TraceWsInspect(reinterpret_cast<const unsigned char*>(pPacketBuffer),dwSize,false,pSession->dwSessionID);
            TraceWsMovement(reinterpret_cast<const unsigned char*>(pPacketBuffer),dwSize,false,pSession->dwSessionID);
            const std::span<const std::uint8_t> wsPacket{reinterpret_cast<const std::uint8_t*>(pPacketBuffer),dwSize};
            if(pHeader->wMsg==86 && dwSize==5)
                INF("WS decompose bag=%u slot=%u option=%u",wsPacket[2],wsPacket[3],wsPacket[4]);
            if(pSession->eState==cssPlaying && cqyh::ws::IsUnavailableSabacStorage(pHeader->wMsg,wsPacket)) {
                    constexpr char8_t text[]=u8"沙巴克仓库暂未开放，请选择普通公会仓库。";
                    const auto size=sizeof(G2C_CHAT_MESSAGE)+sizeof(text)+1;
                    auto* notice=(G2C_CHAT_MESSAGE*)m_pPacketAllocator->Alloc(static_cast<UINT32>(size));
                    if(notice) {
                        memset(notice,0,size);notice->wMsg=g2c_chat_message;notice->wSize=static_cast<UINT16>(size);
                        notice->dwTargetID=cctScreen;notice->dwSrcID=CHAT_SYSTEM_ID;notice->uLocation=cltNormal;
                        memcpy(notice->szMessage,text,sizeof(text));
                        if(!Send(pSession->dwSessionID,(PACKET_BUFFER*)notice,static_cast<UINT32>(size)))m_pPacketAllocator->Free((PACKET_BUFFER*)notice);
                    }
                    m_pPacketAllocator->Free(pPacketBuffer);return;
            }
            auto decoded=pHeader->wMsg==22
                ? cqyh::ws::DecodeTeleportInbound(wsPacket,cqyh::ws::PlayerScene(pSession->dwSessionID).value_or(0),
                    [](std::uint32_t scene,std::uint32_t link){return cqyh::ws::Config().teleportLinks.Find(scene,link);})
                : cqyh::ws::DecodeInbound(wsPacket);
            if(decoded.status == cqyh::ws::Status::Unsupported) {
                if(pHeader->wMsg==39 && dwSize==5) WRN("WS skill slot unsupported: slot=%u spell=%u",wsPacket[2],static_cast<unsigned>(wsPacket[3])|(static_cast<unsigned>(wsPacket[4])<<8));
                static bool noted[ExternalMessage::max_message_count]{};
                if(pHeader->wMsg < ExternalMessage::max_message_count && !noted[pHeader->wMsg]) {
                    noted[pHeader->wMsg]=true;WRN("WS inbound message %u needs business adapter; ignored",pHeader->wMsg);
                }
                m_pPacketAllocator->Free(pPacketBuffer);return;
            }
            if(decoded.status != cqyh::ws::Status::Ok) {
                m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;
            }
            if(pHeader->wMsg==642 && pSession->eState==cssPlaying) {
                const auto* profile=cqyh::ws::PlayerMountState(pSession->dwSessionID);
                restoreProtection=profile&&profile->sixSoulSlots;
            }
            if((pHeader->wMsg==113||pHeader->wMsg==114||pHeader->wMsg==115||pHeader->wMsg==236)&&wsPacket.size()>=6) {
                UINT32 questId=0;memcpy(&questId,wsPacket.data()+2,sizeof(questId));
                if(questId&&!cqyh::ws::Config().questIds.contains(questId)) {
                    // New-client-only quests must not reach GS OnAcceptQuest's
                    // anti-tamper Kick branch. Preserve all rules for loaded IDs.
                    WRN("WS quest rejected before GS: unconfigured quest=%u request=%u",questId,pHeader->wMsg);
                    DoErrorNotify(pSession->dwSessionID,errAcceptQuestScriptUseFail,0,0);
                    constexpr char8_t text[]=u8"该任务暂未开放，请选择其他任务。";
                    const auto size=sizeof(G2C_CHAT_MESSAGE)+sizeof(text)+1;
                    auto* notice=(G2C_CHAT_MESSAGE*)m_pPacketAllocator->Alloc(static_cast<UINT32>(size));
                    if(notice) {
                        memset(notice,0,size);notice->wMsg=g2c_chat_message;notice->wSize=static_cast<UINT16>(size);
                        notice->dwTargetID=cctScreen;notice->dwSrcID=CHAT_SYSTEM_ID;notice->uLocation=cltNormal;
                        memcpy(notice->szMessage,text,sizeof(text));
                        if(!Send(pSession->dwSessionID,(PACKET_BUFFER*)notice,static_cast<UINT32>(size)))m_pPacketAllocator->Free((PACKET_BUFFER*)notice);
                    }
                    m_pPacketAllocator->Free(pPacketBuffer);return;
                }
            }
            if(pHeader->wMsg==20 && decoded.bytes.size()==22 && pSession->eState==cssPlaying) {
                UINT32 target=0;memcpy(&target,decoded.bytes.data()+2,sizeof(target));
                if(target && (target>>28)==0) {
                    // WS's inspect panel also requires513 identity/name data.
                    // GS64 is an actor snapshot, not that panel's identity reply.
                    // Phantom/hero inspect remains GS-only.
                    ExternalMessage::C2M_QUERY_ROLE_INFO query{};
                    query.wMsg=ExternalMessage::c2m_query_role_info;query.dwRoleID=target;
                    auto* frame=m_pPacketAllocator->Alloc(sizeof(query));
                    if(!frame){m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;}
                    memcpy(frame,&query,sizeof(query));
                    if(!CInternalMessageHandler::GetInstance().DoMSClientMsg(pSession->dwSessionID,frame,sizeof(query))) {
                        m_pPacketAllocator->Free(frame);m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;
                    }
                }
            }
            if(pHeader->wMsg==70&&wsPacket.size()==8)
                if(auto state=cqyh::ws::PlayerRefinementState(pSession->dwSessionID))state->Request(wsPacket[2],wsPacket[3]);
            if(!decoded.packets.empty()) {
                // WS settings137 contains many variable updates. Validate the whole
                // expansion before forwarding, and use allocator-backed packets:
                // DoGSClientMsg prepends its internal header into allocator headroom.
                bool valid=pHeader->wMsg==137 && pSession->eState==cssPlaying
                    && decoded.bytes.empty() && decoded.packets.size()<=256;
                for(const auto& packet:decoded.packets) {
                    ExternalMessage::C2G_UPDATE_CLIENT_VARIABLE update{};
                    if(packet.size()!=sizeof(update)) {valid=false;break;}
                    memcpy(&update,packet.data(),sizeof(update));
                    if(update.wMsg!=c2g_update_client_variable) {valid=false;break;}
                }
                if(!valid) {m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;}
                // F12 variable updates are independently validated. A missing or
                // late mount profile must not turn saving into a no-op.
                const bool syncProtection = std::any_of(decoded.packets.begin(), decoded.packets.end(), [](const auto& packet) {
                        ExternalMessage::C2G_UPDATE_CLIENT_VARIABLE update{};
                        memcpy(&update, packet.data(), sizeof(update));
                        return cqyh::f12::swven::IsProtectionVariable(update.byVarIndex);
                    });
                std::vector<PACKET_BUFFER*> frames;
                frames.reserve(decoded.packets.size() + (syncProtection ? 1 : 0));
                for(const auto& packet:decoded.packets) {
                    auto* frame=m_pPacketAllocator->Alloc(static_cast<UINT32>(packet.size()));
                    if(!frame) {
                        for(auto* owned:frames)m_pPacketAllocator->Free(owned);
                        m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;
                    }
                    memcpy(frame,packet.data(),packet.size());frames.push_back(frame);
                }
                const UINT16 apply[] = {cqyh::ws::NativePrivilegeMessage, 6, cqyh::f12::swven::ApplySettings};
                if(syncProtection) {
                    // Queue the apply after all saved keys on the same GS stream.
                    auto* frame = m_pPacketAllocator->Alloc(sizeof(apply));
                    if(!frame) {
                        for(auto* owned : frames) m_pPacketAllocator->Free(owned);
                        m_pPacketAllocator->Free(pPacketBuffer); pSocketSession->Close(); return;
                    }
                    memcpy(frame, apply, sizeof(apply));
                    frames.push_back(frame);
                }
                m_pPacketAllocator->Free(pPacketBuffer);
                for(size_t i=0;i<frames.size();++i) {
                    const auto size=i < decoded.packets.size()
                        ? static_cast<UINT32>(decoded.packets[i].size()) : sizeof(apply);
                    if(!CInternalMessageHandler::GetInstance().DoGSClientMsg(
                        pSession->dwGSSessionID,pSession->dwSessionID,frames[i],size)) {
                        for(size_t j=i;j<frames.size();++j)m_pPacketAllocator->Free(frames[j]);
                        pSocketSession->Close();return;
                    }
                }
                return;
            }
            if(decoded.bytes.empty()) {
                // A valid settings upload can contain no changed variables.
                const bool allowed=pHeader->wMsg==137 && pSession->eState==cssPlaying;
                m_pPacketAllocator->Free(pPacketBuffer);
                if(!allowed)pSocketSession->Close();
                return;
            }
            if(decoded.bytes.size()>dwSize) {
                auto* expanded=m_pPacketAllocator->Alloc(static_cast<UINT32>(decoded.bytes.size()));
                if(!expanded) {m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;}
                m_pPacketAllocator->Free(pPacketBuffer);pPacketBuffer=expanded;
                pHeader=reinterpret_cast<ExternalMessage::MESSAGE_HEADER*>(pPacketBuffer);
            }
            memcpy(pPacketBuffer,decoded.bytes.data(),decoded.bytes.size());
            dwSize=static_cast<UINT32>(decoded.bytes.size());
        } else if(dwSize != 6) {m_pPacketAllocator->Free(pPacketBuffer);pSocketSession->Close();return;}

    }
	// Route data to GS, MS, or LS based on the packet ID
	if (pHeader->wMsg > c2g_message_begin && pHeader->wMsg < ExternalMessage::c2g_message_end)
	{
		LOG_PROCESS_ERROR(pSession->eState == cssPlaying);

		nRetCode = CInternalMessageHandler::GetInstance().DoGSClientMsg(pSession->dwGSSessionID, pSession->dwSessionID, pPacketBuffer, dwSize);
		LOG_PROCESS_ERROR(nRetCode);
        if(restoreProtection) {
            // 642 restores the role to rsPlaying. Its settings callback must
            // follow the translated readiness message on the same GS stream.
            const UINT16 apply[] = {cqyh::ws::NativePrivilegeMessage, 6, cqyh::f12::swven::ApplySettings};
            auto* frame=m_pPacketAllocator->Alloc(sizeof(apply));
            if(frame) {
                memcpy(frame,apply,sizeof(apply));
                if(!CInternalMessageHandler::GetInstance().DoGSClientMsg(
                    pSession->dwGSSessionID,pSession->dwSessionID,frame,sizeof(apply))) {
                    m_pPacketAllocator->Free(frame);
                }
            }
        }
	}
	else if (pHeader->wMsg < ExternalMessage::c2m_message_end)
	{
		LOG_PROCESS_ERROR(pSession->eState == cssPlaying);

		nRetCode = CInternalMessageHandler::GetInstance().DoMSClientMsg(pSession->dwSessionID, pPacketBuffer, dwSize);
		LOG_PROCESS_ERROR(nRetCode);
	}
	else if (pHeader->wMsg < ExternalMessage::c2t_message_end)
	{
		LOG_PROCESS_ERROR(m_MessageFuncList[pHeader->wMsg]);

		nRetCode = (this->*m_MessageFuncList[pHeader->wMsg])(pSession, pPacketBuffer, dwSize);
		LOG_PROCESS_ERROR(nRetCode);

		m_pPacketAllocator->Free(pPacketBuffer);
	}

	if (g_ServerConfig.GT.bLogMessage)
	{
		if (pHeader->wMsg < sizeof(s_nUpMsgCount) / sizeof(s_nUpMsgCount[0]))
		{
			s_nUpMsgCount[pHeader->wMsg]++;
			s_nUpMsgSize[pHeader->wMsg] += dwSize;
		}
	}

	return;
Exit0:
	if (pSession && pHeader)
		CRI("unknown external message id %d size %d from <%08X> state %d", pHeader->wMsg, dwSize, pSession->dwSessionID, pSession->eState);
	else if (pHeader)
		CRI("unknown external message id %d size %d from unknown session", pHeader->wMsg, dwSize);

	if (pPacketBuffer)
		m_pPacketAllocator->Free(pPacketBuffer);

	if (pSocketSession)
		pSocketSession->Close();

	if (pSession)
		pSession->byShutDownType = csdtGT;

	return;
}

void CExternalMessageHandler::OnDisconnected(ISocketSession* pSocketSession, BOOL bPassiveShutdown)
{
	INT32 nRetCode = 0;
	CLIENT_SESSION* pSession = NULL;

	LOG_PROCESS_ERROR(pSocketSession);

	pSession = (CLIENT_SESSION*)pSocketSession->GetUserData();
	PROCESS_ERROR(pSession);        // failed to accept

    if(pSession->bWushuang)cqyh::ws::ForgetConnection(pSession->dwSessionID);

	pSession->pSocketSession = NULL;
	pSession->bConnected = FALSE;

	switch (pSession->eState)
	{
	case cssUnAuthed:
	case cssLSAuthing:
		break;
	case cssMSAuthing:
	case cssAuthed:
	case cssInQueue:
	case cssRoleOperating:
	case cssCreatingRole:
	case cssDeletingRole:
	case cssEnteringGame:
	case cssPlaying:
	case cssReturnSelectRole:
	{
		nRetCode = CInternalMessageHandler::GetInstance().DoMSClientShutdown(pSession->dwSessionID, pSession->byShutDownType);
		LOG_PROCESS_ERROR(nRetCode);
	}
		break;
	default:
		LOG_PROCESS_ERROR(FALSE);
		break;
	}

Exit0:
	if (pSession)
	{
		UINT32 dwNoGroupSessionID = pSession->dwSessionID;
		SET_GROUP_INDEX_TO_SESSION_ID(dwNoGroupSessionID, 0);
		INF("<%08x> disconnected(no group id<%08X>),disconnect type(%d), total %d", pSession->dwSessionID, dwNoGroupSessionID, pSession->byShutDownType, CGTSessionMgr::GetInstance().GetClientSessionCount() - 1);
		//g_SetStatisInfo(statRoleCount, CGTSessionMgr::GetInstance().GetClientSessionCount() - 1);
		GT_SYS_LOG_SUCCESS(pSession);
		CGTSessionMgr::GetInstance().DelClientSession(pSession);
	}

	return;
}

CExternalMessageHandler::CExternalMessageHandler()
{
	m_pNet = NULL;
	m_pPacketAllocator = NULL;
	m_pClientSocketAcceptor = NULL;
	m_pRoot = NULL;
	memset(m_MessageFuncList, 0, sizeof(m_MessageFuncList));
}

CExternalMessageHandler::~CExternalMessageHandler()
{
	UnInit();
}

BOOL CExternalMessageHandler::Init(INet* pNet, IPacketAllocator* pPacketAllocator)
{
	INT32 nRetCode = 0;

	LOG_PROCESS_ERROR(pNet);

	m_pNet = pNet;
	m_pPacketAllocator = pPacketAllocator;

	m_pRoot = trie_create();
	LOG_PROCESS_ERROR(m_pRoot);

	nRetCode = trie_insert(m_pRoot, g_szCensoredWordList);
	LOG_PROCESS_ERROR(nRetCode);

	nRetCode = trie_insert(m_pRoot, g_GWConfig.szCensoredWordList);
	LOG_PROCESS_ERROR(nRetCode);

	m_MessageFuncList[c2t_login_req] = &CExternalMessageHandler::OnLoginReq;
	m_MessageFuncList[c2t_create_role] = &CExternalMessageHandler::OnCreateRole;
	m_MessageFuncList[c2t_delete_role] = &CExternalMessageHandler::OnDeleteRole;
	m_MessageFuncList[c2t_undelete_role] = &CExternalMessageHandler::OnUnDeleteRole;
	m_MessageFuncList[c2t_forever_delete_role] = &CExternalMessageHandler::OnForeverDeleteRole;
	m_MessageFuncList[c2t_select_role] = &CExternalMessageHandler::OnSelectRole;
	m_MessageFuncList[c2t_ping] = &CExternalMessageHandler::OnPing;

	LOG_PROCESS_ERROR(sizeof(g_ServerConfig.Common.IpWhiteList) / sizeof(g_ServerConfig.Common.IpWhiteList[0]) < MAX_WHITE_LIST_SIZE);
	LOG_PROCESS_ERROR(sizeof(g_ServerConfig.Common.UserWhiteList) / sizeof(g_ServerConfig.Common.UserWhiteList[0]) < MAX_WHITE_LIST_SIZE);

	INF("user white list");
	for (INT32 nIndex = 1; nIndex < sizeof(g_ServerConfig.Common.UserWhiteList) / sizeof(g_ServerConfig.Common.UserWhiteList[0]); nIndex++)
	{
		if (g_ServerConfig.Common.UserWhiteList[nIndex].szUserName[0] == 0)
			break;

		INF("user name : %s", g_ServerConfig.Common.UserWhiteList[nIndex].szUserName);
	}

	INF("ip white list");
	for (INT32 nIndex = 1; nIndex < sizeof(g_ServerConfig.Common.IpWhiteList) / sizeof(g_ServerConfig.Common.IpWhiteList[0]); nIndex++)
	{
		if (g_ServerConfig.Common.IpWhiteList[nIndex].szIP[0] == 0)
			break;

		INF("ip address : %s mask %s", g_ServerConfig.Common.IpWhiteList[nIndex].szIP, g_ServerConfig.Common.IpWhiteList[nIndex].szMask);
	}

	nRetCode = compress(s_MessageSizeBuffer, (uLongf*)&s_nMessageSizeBufferSize, 
		(const Bytef*)g_nS2CMessageSize, (max_message_count - 1) * sizeof(INT32));
	LOG_PROCESS_ERROR(nRetCode == Z_OK);
	INF("external message version %u.%u, crc %08X, message size buffer size %d", 
		EXTERNAL_MESSAGE_MAJOR_VERSION, EXTERNAL_MESSAGE_MINOR_VERSION, g_nMessageVersion, s_nMessageSizeBufferSize);

	return TRUE;
Exit0:
	return FALSE;
}

BOOL CExternalMessageHandler::UnInit(void)
{
	INT32 nRetCode = 0;

	m_pNet = NULL;
	m_pPacketAllocator = NULL;

	if (m_pRoot)
	{
		nRetCode = trie_destroy(m_pRoot);
		LOG_CHECK_ERROR(nRetCode);

		m_pRoot = NULL;
	}

	return TRUE;
}

CExternalMessageHandler& CExternalMessageHandler::GetInstance(void)
{
	return ms_Instance;
}

BOOL CExternalMessageHandler::Send(UINT32 dwSessionID, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize, INT32 nOffset)
{
	UINT32 msgID = 0;
	INT32 nRetCode = 0;

	CLIENT_SESSION* pSession = CGTSessionMgr::GetInstance().FindClientSession(dwSessionID);
	PROCESS_ERROR(pSession);
	LOG_PROCESS_ERROR(pSession->pSocketSession);


	msgID = ((MESSAGE_HEADER*)(pPacketBuffer + nOffset))->wMsg;

	if (g_ServerConfig.GT.bLogMessage)
	{
		if (msgID < sizeof(s_nDownMsgCount) / sizeof(s_nDownMsgCount[0]))
		{
			s_nDownMsgCount[msgID]++;
			s_nDownMsgSize[msgID] += dwSize;
		}
	}

	//LOG_PROCESS_ERROR(msgID < ExternalMessage::max_message_count )
	if (msgID >= ExternalMessage::max_message_count)
	{
		CRI("MSG ID %d too big!", msgID);
		LOG_PROCESS_ERROR(FALSE);
	}

    if(pSession->bWushuang) {
        cqyh::ws::LoginAckSettings settings;
        const auto* native=reinterpret_cast<const unsigned char*>(pPacketBuffer+nOffset);
        if(msgID==g2c_sync_game_data_begin&&dwSize==sizeof(G2C_SYNC_GAME_DATA_BEGIN)){
            G2C_SYNC_GAME_DATA_BEGIN begin{};memcpy(&begin,native,sizeof(begin));
            cqyh::ws::ObservePlayer(pSession->dwSessionID,begin.dwRoleID,begin.byLevel);
        }else if(msgID==g2c_role_level_up&&dwSize==sizeof(G2C_ROLE_LEVEL_UP)){
            G2C_ROLE_LEVEL_UP level{};memcpy(&level,native,sizeof(level));
            cqyh::ws::ObservePlayerLevel(level.dwRoleID,level.byLevel);
        }else if(msgID==t2c_return_select_role)cqyh::ws::ForgetPlayer(pSession->dwSessionID);
        settings.mountState = cqyh::ws::PlayerMountState(pSession->dwSessionID);
        settings.refinement = cqyh::ws::PlayerRefinementState(pSession->dwSessionID);
        settings.openingNode = cqyh::ws::Config().openingNode;
        settings.openingDate = cqyh::ws::Config().openingDate;
        settings.sceneState=0; // No line-load state exists in native weather; query538 supplies real state.
        if(msgID==g2c_enter_scene&&dwSize==sizeof(G2C_ENTER_SCENE)){
            G2C_ENTER_SCENE scene{};memcpy(&scene,native,sizeof(scene));
            settings.sceneRouteId=static_cast<std::uint32_t>(scene.nSceneID);
            cqyh::ws::ObservePlayerScene(pSession->dwSessionID,static_cast<std::uint32_t>(scene.nSceneTempID));
        }
        if(msgID==g2c_changescene_enter&&dwSize==sizeof(G2C_CHANGESCENE_ENTER)){
            G2C_CHANGESCENE_ENTER scene{};memcpy(&scene,native,sizeof(scene));
            settings.sceneRouteId=static_cast<std::uint32_t>(scene.nSceneID);
            cqyh::ws::ObservePlayerScene(pSession->dwSessionID,static_cast<std::uint32_t>(scene.nSceneTempID));
        }
        settings.isEquipmentTemplate=[](std::uint32_t id){return cqyh::ws::Config().equipmentIds.contains(id);};
        settings.roleLevel=cqyh::ws::PlayerLevel;
        settings.boundOnPurchase=[](std::uint32_t id)->std::optional<bool>{
            const auto& types=cqyh::ws::Config().itemBindTypes;auto found=types.find(id);
            if(found==types.end())return std::nullopt;
            return found->second==3||found->second==10;
        };
        auto encoded = cqyh::ws::EncodeOutbound({reinterpret_cast<const std::uint8_t*>(pPacketBuffer+nOffset),dwSize},pSession->szUserName,settings);
        if(encoded.status == cqyh::ws::Status::Unsupported) {
            static bool noted[ExternalMessage::max_message_count]{};
            if(msgID < ExternalMessage::max_message_count && !noted[msgID]) {noted[msgID]=true;WRN("WS outbound message %u needs codec; suppressed",msgID);}
            m_pPacketAllocator->Free(pPacketBuffer); return TRUE;
        }
        if(encoded.status != cqyh::ws::Status::Ok) return FALSE;
        if(!encoded.bytes.empty()) encoded.packets.push_back(std::move(encoded.bytes));
        // A native appearance list becomes separate WS messages; encrypt each payload independently.
        for(const auto& packet:encoded.packets) {
            if(!cqyh::ws::ValidServerFrame(packet)) {
                ERR("WS refused outbound frame inconsistent with advertised table: session=%08X id=%u size=%u",pSession->dwSessionID,
                    packet.size()>=2 ? unsigned(packet[0])|(unsigned(packet[1])<<8):0,unsigned(packet.size()));
                return FALSE;
            }
            TraceWsInspect(packet.data(),packet.size(),true,pSession->dwSessionID);
            TraceWsMovement(packet.data(),packet.size(),true,pSession->dwSessionID);
            static std::atomic<unsigned> frameBudget{256};
            static const bool traceFrames=GetPrivateProfileIntA("WS","TraceMovement",0,".\\ws-compat.ini")!=0;
            if(traceFrames){auto left=frameBudget.load();while(left&&!frameBudget.compare_exchange_weak(left,left-1)){}
                if(left)INF("WS frame S2C session=%08X native=%u id=%u size=%u",pSession->dwSessionID,msgID,
                    unsigned(packet[0])|(unsigned(packet[1])<<8),unsigned(packet.size()));}
            auto* wire=m_pPacketAllocator->Alloc(static_cast<UINT32>(packet.size()));
            if(!wire) return FALSE;
            memcpy(wire,packet.data(),packet.size());
            const auto wireId=packet.size() >= 2 ? static_cast<unsigned char>(wire[0]) | (static_cast<unsigned char>(wire[1])<<8) : 0;
            if(wireId != 1002) for(size_t i=4;i<packet.size();++i) wire[i]^=129;
            const auto sent=pSession->pSocketSession->Send(wire,static_cast<UINT32>(packet.size()),0);
            if(sent!=packet.size()) {m_pPacketAllocator->Free(wire);return FALSE;}
        }
        m_pPacketAllocator->Free(pPacketBuffer); return TRUE;
    }
	// Encrypt
	if (pSession->byEncryptCode)
	{
		for (INT32 nIndex = nOffset + sizeof(FLEX_MESSAGE_HEADER); nIndex < dwSize + nOffset; nIndex++)
		{
			pPacketBuffer[nIndex] = pPacketBuffer[nIndex] ^ pSession->byEncryptCode;
		}
	}

	nRetCode = pSession->pSocketSession->Send(pPacketBuffer, dwSize, nOffset);
	LOG_PROCESS_ERROR(nRetCode == dwSize);

	g_ChangeStatisInfo(statExternalNetflowOutgoing, (INT32)dwSize);
	g_ChangeStatisInfo(statExternalPacketOutgoing, 1);

	return TRUE;
Exit0:
	//CRI("CExternalMessageHandler::Send failed, dwSessionID=%x", dwSessionID);
	return FALSE;
}

inline BOOL CExternalMessageHandler::_CheckCensoredWord(const char* pcszText)
{
	return trie_search(m_pRoot, pcszText);
}

void CExternalMessageHandler::DoErrorNotify(UINT32 dwSessionID, INT32 nErrorCode, INT32 nParam1, INT32 nParam2)
{
	INT32 nRetCode = 0;

	T2C_ERROR_NOTIFY* pMsg = (T2C_ERROR_NOTIFY*)m_pPacketAllocator->Alloc(sizeof(T2C_ERROR_NOTIFY));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_error_notify;
	pMsg->nErrCode = nErrorCode;
	pMsg->nParam1 = nParam1;
	pMsg->nParam2 = nParam2;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_ERROR_NOTIFY));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}

void CExternalMessageHandler::DoLoginAck(UINT32 dwSessionID)
{
	INT32 nRetCode = 0;
	CLIENT_SESSION* pSession = NULL;

	T2C_LOGIN_ACK* pMsg = (T2C_LOGIN_ACK*)m_pPacketAllocator->Alloc(sizeof(T2C_LOGIN_ACK) + s_nMessageSizeBufferSize);
	LOG_PROCESS_ERROR(pMsg);

	pSession = CGTSessionMgr::GetInstance().FindClientSession(dwSessionID);
	PROCESS_ERROR(pSession);

	pMsg->wMsg = t2c_login_ack;
	pMsg->wSize = sizeof(T2C_LOGIN_ACK) + s_nMessageSizeBufferSize;

	strxcpy(pMsg->szUserName, pSession->szUserName, USER_NAME_LEN);

	//memset(pMsg->szUserPassword, 0, USER_PASSWORD_LEN);    // Default code
	strxcpy(pMsg->szUserPassword, pSession->szPassword, USER_PASSWORD_LEN);    // Custom code

	pMsg->bAdult = pSession->bAdult;
	pMsg->byEncryptCode = g_ServerConfig.GT.nEncryptCode;
	pMsg->dwClientOption = g_GWConfig.dwClientOption;    // Previously gtconfig.lua; now gameworldconfig.lua
	memcpy(pMsg->szMessageSize, s_MessageSizeBuffer, s_nMessageSizeBufferSize);

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, pMsg->wSize);
	LOG_PROCESS_ERROR(nRetCode);

	pSession->byEncryptCode = pSession->bWushuang ? 129 : (UINT8)g_ServerConfig.GT.nEncryptCode;

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;

}

void CExternalMessageHandler::DoSyncRoleList(UINT32 dwSessionID, INT32 nRoleCount, char BaseData[])
{
	INT32 nRetCode = 0;
	ROLE_DB_BASE_DATA* pBaseData = NULL;

	T2C_SYNC_ROLE_LIST* pMsg = (T2C_SYNC_ROLE_LIST*)m_pPacketAllocator->Alloc(sizeof(T2C_SYNC_ROLE_LIST));
	LOG_PROCESS_ERROR(pMsg);

	pBaseData = (ROLE_DB_BASE_DATA*)BaseData;

	pMsg->wMsg = t2c_sync_role_list;
	pMsg->byCount = nRoleCount;
	for (INT32 nIndex = 0; nIndex < nRoleCount; nIndex++)
	{
		pMsg->RoleData[nIndex].dwRoleID = pBaseData[nIndex].dwRoleID;
		strxcpy(pMsg->RoleData[nIndex].szRoleName, pBaseData[nIndex].szRoleName, ROLE_NAME_LEN);
        strxcpy(pMsg->RoleData[nIndex].szGuildName, pBaseData[nIndex].szGuildName, GUILD_NAME_LEN);
		pMsg->RoleData[nIndex].byClass = pBaseData[nIndex].byClass;
		pMsg->RoleData[nIndex].bySex = pBaseData[nIndex].bySex;
		pMsg->RoleData[nIndex].byHairType = pBaseData[nIndex].byHairType;
		pMsg->RoleData[nIndex].byHairColor = pBaseData[nIndex].byHairColor;
		pMsg->RoleData[nIndex].byFaceType = pBaseData[nIndex].byFaceType;
		pMsg->RoleData[nIndex].bySkinColor = pBaseData[nIndex].bySkinColor;
		pMsg->RoleData[nIndex].byLevel = pBaseData[nIndex].byLevel;
		pMsg->RoleData[nIndex].nSceneTempID = pBaseData[nIndex].nSceneTempID;
		pMsg->RoleData[nIndex].byRefineFx = pBaseData[nIndex].byRefineFx;
		pMsg->RoleData[nIndex].dwSaveTime = pBaseData[nIndex].dwSaveTime;
		pMsg->RoleData[nIndex].dwDeleteTime = pBaseData[nIndex].dwDeleteTime;

		memcpy(pMsg->RoleData[nIndex].nAvatar, pBaseData[nIndex].nAvatar,
			sizeof(pMsg->RoleData[nIndex].nAvatar));
	}

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_SYNC_ROLE_LIST));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;

}

void CExternalMessageHandler::DoSelectRoleAck(UINT32 dwSessionID, UINT32 dwRoleID)
{
	INT32 nRetCode = 0;

	T2C_SELECT_ROLE_ACK* pMsg = (T2C_SELECT_ROLE_ACK*)m_pPacketAllocator->Alloc(sizeof(T2C_SELECT_ROLE_ACK));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_select_role_ack;
	pMsg->dwRoleID = dwRoleID;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_SELECT_ROLE_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;

}

void CExternalMessageHandler::DoCreateRoleAck(UINT32 dwSessionID, CHAR BaseData[])
{
	INT32 nRetCode = 0;
	ROLE_DB_BASE_DATA* pBaseData = NULL;

	T2C_CREATE_ROLE_ACK* pMsg = (T2C_CREATE_ROLE_ACK*)m_pPacketAllocator->Alloc(sizeof(T2C_CREATE_ROLE_ACK));
	LOG_PROCESS_ERROR(pMsg);
	// Pooled packets are not zeroed. New roles have no saved refinement/delete
	// metadata yet; do not serialize stale bytes from a previous allocation.
	memset(pMsg, 0, sizeof(*pMsg));

	pBaseData = (ROLE_DB_BASE_DATA*)BaseData;

	pMsg->wMsg = t2c_create_role_ack;

	pMsg->RoleData.dwRoleID = pBaseData->dwRoleID;
	strxcpy(pMsg->RoleData.szRoleName, pBaseData->szRoleName, ROLE_NAME_LEN);
    pMsg->RoleData.szGuildName[0] = 0;
	pMsg->RoleData.byClass = pBaseData->byClass;
	pMsg->RoleData.bySex = pBaseData->bySex;
	pMsg->RoleData.byHairType = pBaseData->byHairType;
	pMsg->RoleData.byHairColor = pBaseData->byHairColor;
	pMsg->RoleData.byFaceType = pBaseData->byFaceType;
	pMsg->RoleData.bySkinColor = pBaseData->bySkinColor;
	pMsg->RoleData.byLevel = pBaseData->byLevel;

	pMsg->RoleData.nSceneTempID = pBaseData->nSceneTempID;

	memcpy(pMsg->RoleData.nAvatar, pBaseData->nAvatar, sizeof(pMsg->RoleData.nAvatar));

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_CREATE_ROLE_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);

	return;
}

void CExternalMessageHandler::DoDeleteRoleAck(UINT32 dwSessionID, UINT32 dwRoleID)
{
	INT32 nRetCode = 0;

	T2C_DELETE_ROLE_ACK* pMsg = (T2C_DELETE_ROLE_ACK*)m_pPacketAllocator->Alloc(
		sizeof(T2C_DELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_delete_role_ack;
	pMsg->dwRoleID = dwRoleID;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_DELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}

void CExternalMessageHandler::DoUnDeleteRoleAck(UINT32 dwSessionID, UINT32 dwRoleID)
{
	INT32 nRetCode = 0;

	T2C_UNDELETE_ROLE_ACK* pMsg = (T2C_UNDELETE_ROLE_ACK*)m_pPacketAllocator->Alloc(
		sizeof(T2C_UNDELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_undelete_role_ack;
	pMsg->dwRoleID = dwRoleID;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_UNDELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}

void CExternalMessageHandler::DoForeverDeleteRoleAck(UINT32 dwSessionID, UINT32 dwRoleID)
{
	INT32 nRetCode = 0;

	T2C_FOREVER_DELETE_ROLE_ACK* pMsg = (T2C_FOREVER_DELETE_ROLE_ACK*)m_pPacketAllocator->Alloc(
		sizeof(T2C_FOREVER_DELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_forever_delete_role_ack;
	pMsg->dwRoleID = dwRoleID;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_FOREVER_DELETE_ROLE_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}

void CExternalMessageHandler::DoReturnSelectRole(UINT32 dwSessionID)
{
	INT32 nRetCode = 0;

	T2C_RETURN_SELECT_ROLE* pMsg = (T2C_RETURN_SELECT_ROLE*)m_pPacketAllocator->Alloc(sizeof(T2C_RETURN_SELECT_ROLE));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_return_select_role;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_RETURN_SELECT_ROLE));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}


void CExternalMessageHandler::DoPingAck(UINT32 dwSessionID, UINT32 dwPingTick)
{
	INT32 nRetCode = 0;

	T2C_PING_ACK* pMsg = (T2C_PING_ACK*)m_pPacketAllocator->Alloc(
		sizeof(T2C_PING_ACK));
	LOG_PROCESS_ERROR(pMsg);

	pMsg->wMsg = t2c_ping_ack;
	pMsg->dwPingTick = dwPingTick;

	nRetCode = Send(dwSessionID, (PACKET_BUFFER*)pMsg, sizeof(T2C_PING_ACK));
	LOG_PROCESS_ERROR(nRetCode);

	return;
Exit0:
	if (pMsg)
		m_pPacketAllocator->Free((PACKET_BUFFER*)pMsg);
	return;
}


BOOL CExternalMessageHandler::OnLoginReq(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	SYST("OnLoginReq  1");

	INT32 nResult = errUnknownError;
	INT32 nRetCode = 0;
	UINT32 dwOldSessionID = 0;
	C2T_LOGIN_REQ* pMsg = (C2T_LOGIN_REQ*)pPacketBuffer;

	LOG_PROCESS_ERROR(pSession->eState == cssUnAuthed);

	// Write a null terminator
	pMsg->szUserName[USER_NAME_LEN - 1] = 0;
	pMsg->szPassword[USER_PASSWORD_LEN - 1] = 0;

	// Convert uppercase letters to lowercase
	_strlwr(pMsg->szUserName);
	// Passwords are case-sensitive at the account service; preserve their bytes.

	// Copy
	strxcpy(pSession->szUserName, pMsg->szUserName, USER_NAME_LEN);
	strxcpy(pSession->szPassword, pMsg->szPassword, USER_PASSWORD_LEN);

	LOG_PROCESS_ERROR(pMsg->byGroup < MAX_SERVER_GROUP_COUNT);
	LOG_PROCESS_ERROR(g_ServerConfig.MS.nInitGroup & (1 << pMsg->byGroup));
	PROCESS_ERROR_RET_CODE(pMsg->wMajorVersion == EXTERNAL_MESSAGE_MAJOR_VERSION, errLoginErrorVersion);

	SYST("OnLoginReq  2");
	if (!CGTSessionMgr::GetInstance().IsOpened(pMsg->byGroup))
	{
		PROCESS_ERROR_RET_CODE(pSession->bIpWhiteList, errLoginServerNotReady);
	}
	pSession->byServerGroup = pMsg->byGroup;
	if (g_ServerConfig.GroupConfig[pMsg->byGroup].nMappedGroupID > 0 &&
		g_ServerConfig.GroupConfig[pMsg->byGroup].nMappedGroupID < MAX_SERVER_GROUP_COUNT)
	{
		pMsg->byGroup = g_ServerConfig.GroupConfig[pMsg->byGroup].nMappedGroupID;
	}

	dwOldSessionID = pSession->dwSessionID;
	SET_GROUP_INDEX_TO_SESSION_ID(pSession->dwSessionID, pMsg->byGroup);

	SYST("OnLoginReq  3");
	nRetCode = CInternalMessageHandler::GetInstance().DoLSLoginReq(
		pSession->dwSessionID, pMsg->szUserName, pMsg->szPassword, pMsg->szSessionID);
	LOG_PROCESS_ERROR(nRetCode);

	SYST("OnLoginReq  4");
	pSession->eState = cssLSAuthing;
	pSession->qwTimer = GetTickCountEx() + g_ServerConfig.GT.nLoginAuthTimeout;

	nRetCode = pSession->pSocketSession->GetRemoteAddress(pSession->dwClientIp, pSession->wClientPort);
	LOG_CHECK_ERROR(nRetCode);

	SYST("OnLoginReq  5");
	strxcpy(pSession->szMac, pMsg->szMac, MAC_ADDRESS_LEN);

	SYST("session<%08X>, state[%d], message %u.%u, crc %08X after CExternalMessageHandler::OnLoginReq success.",
		pSession->dwSessionID, pSession->eState, pMsg->wMajorVersion, pMsg->wMinorVersion, pMsg->dwCRC);
	SYST("OnLoginReq  6");

	return TRUE;
Exit0:
	if (nResult != errUnknownError)
		DoErrorNotify(pSession->dwSessionID, nResult, 0, 0);

	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnSelectRole(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	C2T_SELECT_ROLE* pMsg = (C2T_SELECT_ROLE*)pPacketBuffer;
	INT32 nIndex = 0;

	// An invalid state here may indicate a cheating attempt or a client bug
	LOG_PROCESS_ERROR(pSession->eState == cssRoleOperating);

	LOG_PROCESS_ERROR(pSession->byRoleCount > 0);

	for (; nIndex < pSession->byRoleCount; nIndex++)
	{
		if (pSession->RoleList[nIndex].dwRoleID == pMsg->dwRoleID)
			break;
	}
	// Not found: possible cheating attempt or client bug
	LOG_PROCESS_ERROR(nIndex < pSession->byRoleCount);
	LOG_PROCESS_ERROR(pSession->RoleList[nIndex].byDeleted == 0);

	nRetCode = CInternalMessageHandler::GetInstance().DoMSQueryScene(pSession->dwSessionID, pMsg->dwRoleID);
	LOG_PROCESS_ERROR(nRetCode);

	pSession->eState = cssEnteringGame;

	GT_SYS_LOG_SUCCESS(pSession);
	return TRUE;
Exit0:

	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnCreateRole(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	wchar_t wcName[ROLE_NAME_LEN];
	wchar_t* pwcName = wcName;
	INT32 nNameStringLen = 0;
	INT32 nUsableRoles = 0;
	CreateRoleParam p;
	C2T_CREATE_ROLE* pMsg = (C2T_CREATE_ROLE*)pPacketBuffer;

	// An invalid state here may indicate a cheating attempt or a client bug
	LOG_PROCESS_ERROR(pSession->eState == cssRoleOperating);

	LOG_PROCESS_ERROR(strlen(pMsg->szRoleName) > 0);
	LOG_PROCESS_ERROR(strlen(pMsg->szRoleName) < ROLE_NAME_LEN);

	LOG_PROCESS_ERROR(pMsg->byHairType < MAX_ROLE_HAIR_TYPE);
	LOG_PROCESS_ERROR(pMsg->byHairColor < MAX_ROLE_HAIR_COLOR);
	LOG_PROCESS_ERROR(pMsg->byFaceType < MAX_ROLE_FACE_TYPE);
	LOG_PROCESS_ERROR(pMsg->bySkinColor < MAX_ROLE_SKIN_COLOR);

	if (pSession->byRoleCount >= MAX_ROLE_PER_USER)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleTooMany, 0, 0);
		PROCESS_SUCCESS(TRUE);
	}

	for (UINT8 i = 0; i < pSession->byRoleCount; i++)
	{
		if (pSession->RoleList[i].byDeleted == 0)
			nUsableRoles++;
	}
	if (nUsableRoles >= MAX_USABLE_ROLE_PER_USER)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleTooMany, 0, 0);
		PROCESS_SUCCESS(TRUE);
	}

	if (!pSession->bUserWhiteList && _CheckCensoredWord(pMsg->szRoleName))
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleCensoredWord, 0, 0);
		PROCESS_SUCCESS(TRUE);
	}

	memset(wcName, 0, sizeof(wcName));
	nRetCode = utf8_to_wchar(pMsg->szRoleName, strlen(pMsg->szRoleName), wcName, ROLE_NAME_LEN, 0);
	LOG_PROCESS_ERROR(nRetCode > 0);
	LOG_PROCESS_ERROR(nRetCode < ROLE_NAME_LEN);

	while (*pwcName)
	{
		if (*pwcName >= '0' && *pwcName <= 'z')
			nNameStringLen += 2;
		else
			nNameStringLen += 3;
		++pwcName;
	}
	if (nNameStringLen > 24)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleNameLength, 0, 0);
		PROCESS_SUCCESS(TRUE);
	}

	p.bySex = pMsg->bySex;
	p.byClass = pMsg->byClass;
	p.byHairType = pMsg->byHairType;
	p.byHairColor = pMsg->byHairColor;
	p.byFaceType = pMsg->byFaceType;
	p.bySkinColor = pMsg->bySkinColor;

	nRetCode = CInternalMessageHandler::GetInstance().DoMSCheckNewName(pSession->dwSessionID, pMsg->szRoleName, (const char*)&p, sizeof(p));
	if (!nRetCode)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleNameServerNotConnected, 0, 0);
		PROCESS_SUCCESS(TRUE);
	}

	pSession->eState = cssCreatingRole;

Exit1:
	GT_SYS_LOG_SUCCESS(pSession);
	return TRUE;

Exit0:
	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnDeleteRole(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	C2T_DELETE_ROLE* pMsg = (C2T_DELETE_ROLE*)pPacketBuffer;
	INT32 nIndex = 0;
	INT32 nDeletedRoles = 0;

	// An invalid state here may indicate a cheating attempt or a client bug
	LOG_PROCESS_ERROR(pSession->eState == cssRoleOperating);

	LOG_PROCESS_ERROR(pSession->byRoleCount > 0);

	for (; nIndex < pSession->byRoleCount; nIndex++)
	{
		if (pSession->RoleList[nIndex].dwRoleID == pMsg->dwRoleID)
			break;
	}
	// Not found: possible cheating attempt or client bug
	LOG_PROCESS_ERROR(nIndex < pSession->byRoleCount);
	LOG_PROCESS_ERROR(pSession->RoleList[nIndex].byDeleted == 0);

	for (UINT8 i = 0; i < pSession->byRoleCount; i++)
	{
		if (pSession->RoleList[i].byDeleted == 1)
			nDeletedRoles++;
	}
	if (nDeletedRoles >= MAX_DELETE_ROLE_PER_USER)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleTooMany, MAX_DELETE_ROLE_PER_USER, nDeletedRoles);
		return TRUE; // Expected capacity refusal; keep selection state and connection.
	}

	nRetCode = CInternalMessageHandler::GetInstance().DoDBDeleteRole(pSession->dwSessionID, pMsg->dwRoleID);
	LOG_PROCESS_ERROR(nRetCode);

	pSession->eState = cssDeletingRole;

	GT_SYS_LOG_SUCCESS(pSession);
	return TRUE;
Exit0:

	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnUnDeleteRole(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	C2T_UNDELETE_ROLE* pMsg = (C2T_UNDELETE_ROLE*)pPacketBuffer;
	INT32 nIndex = 0;
	INT32 nUsableRoles = 0;

	// An invalid state here may indicate a cheating attempt or a client bug
	LOG_PROCESS_ERROR(pSession->eState == cssRoleOperating);

	LOG_PROCESS_ERROR(pSession->byRoleCount > 0);

	for (; nIndex < pSession->byRoleCount; nIndex++)
	{
		if (pSession->RoleList[nIndex].dwRoleID == pMsg->dwRoleID)
			break;
	}
	// Not found: possible cheating attempt or client bug
	LOG_PROCESS_ERROR(nIndex < pSession->byRoleCount);
	LOG_PROCESS_ERROR(pSession->RoleList[nIndex].byDeleted == 1);

	for (UINT8 i = 0; i < pSession->byRoleCount; i++)
	{
		if (pSession->RoleList[i].byDeleted == 0)
			nUsableRoles++;
	}
	if (nUsableRoles >= MAX_USABLE_ROLE_PER_USER)
	{
		DoErrorNotify(pSession->dwSessionID, errLoginCreateRoleTooMany, MAX_USABLE_ROLE_PER_USER, nUsableRoles);
		return TRUE;
	}

	nRetCode = CInternalMessageHandler::GetInstance().DoDBUnDeleteRole(pSession->dwSessionID, pMsg->dwRoleID);
	LOG_PROCESS_ERROR(nRetCode);

	pSession->eState = cssDeletingRole;

	GT_SYS_LOG_SUCCESS(pSession);
	return TRUE;
Exit0:

	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnForeverDeleteRole(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	C2T_FOREVER_DELETE_ROLE* pMsg = (C2T_FOREVER_DELETE_ROLE*)pPacketBuffer;
	INT32 nIndex = 0;

	// An invalid state here may indicate a cheating attempt or a client bug
	LOG_PROCESS_ERROR(pSession->eState == cssRoleOperating);

	LOG_PROCESS_ERROR(pSession->byRoleCount > 0);

	for (; nIndex < pSession->byRoleCount; nIndex++)
	{
		if (pSession->RoleList[nIndex].dwRoleID == pMsg->dwRoleID)
			break;
	}
	// Not found: possible cheating attempt or client bug
	LOG_PROCESS_ERROR(nIndex < pSession->byRoleCount);
	LOG_PROCESS_ERROR(pSession->RoleList[nIndex].byDeleted == 1);

	nRetCode = CInternalMessageHandler::GetInstance().DoDBForeverDeleteRole(pSession->dwSessionID, pMsg->dwRoleID);
	LOG_PROCESS_ERROR(nRetCode);

	pSession->eState = cssDeletingRole;

	GT_SYS_LOG_SUCCESS(pSession);
	return TRUE;
Exit0:

	GT_SYS_LOG_ERROR(pSession);
	return FALSE;
}

BOOL CExternalMessageHandler::OnPing(CLIENT_SESSION* pSession, PACKET_BUFFER* pPacketBuffer, UINT32 dwSize)
{
	INT32 nRetCode = 0;
	C2T_PING* pMsg = (C2T_PING*)pPacketBuffer;

	if (pSession->eState == cssPlaying)
		pSession->qwTimer = GetTickCountEx() + g_ServerConfig.GT.nPlayingTimeout;

	CExternalMessageHandler::GetInstance().DoPingAck(pSession->dwSessionID, pMsg->dwPingTick);

	return TRUE;
}

// WS authenticates the launcher's already-issued ticket; no password is sent to the client or LS.
BOOL CExternalMessageHandler::OnWsLogin(CLIENT_SESSION* session, PACKET_BUFFER* data, UINT32 size) {
    if(size != 164 || session->eState != cssUnAuthed) return FALSE;
    const auto& config=cqyh::ws::Config();
    if(config.group >= MAX_SERVER_GROUP_COUNT || !(g_ServerConfig.MS.nInitGroup & (1 << config.group))
        || !CGTSessionMgr::GetInstance().IsOpened(config.group)) return FALSE;
    const auto* begin=reinterpret_cast<const char*>(data+72);
    const auto length=strnlen(begin,38);
    if(length != 32) return FALSE;
    memcpy(session->szMac,data+136,17);session->szMac[17]=0;
    for(unsigned i=0;i<17;++i) {
        const auto ch=static_cast<unsigned char>(session->szMac[i]);
        if(i%3==2 ? ch!=':' : !isxdigit(ch)) return FALSE;
    }
    session->byServerGroup=static_cast<UINT8>(config.group);
    SET_GROUP_INDEX_TO_SESSION_ID(session->dwSessionID,config.group);
    if(!session->pSocketSession->GetRemoteAddress(session->dwClientIp,session->wClientPort)) return FALSE;
    if(!cqyh::ws::BeginAuthentication(session->dwSessionID,std::string(begin,length))) return FALSE;
    session->eState=cssLSAuthing;
    session->qwTimer=GetTickCountEx()+g_ServerConfig.GT.nLoginAuthTimeout;
    return TRUE;
}
void CExternalMessageHandler::OnWsAuthenticationComplete(UINT32 id, bool accepted, const char* user) {
    auto* session=CGTSessionMgr::GetInstance().FindClientSession(id);
    if(!session || !session->bWushuang || !session->pSocketSession || session->eState!=cssLSAuthing) return;
    if(!accepted) {DoErrorNotify(id,errLoginUnknownError,0,0);session->pSocketSession->Close();return;}
    strxcpy(session->szUserName,user,USER_NAME_LEN);session->szPassword[0]=0;
    strxcpy(session->szOASessionID,"ws-ticket",OA_SESSION_ID_LEN);
    session->eState=cssMSAuthing;
    session->qwTimer=GetTickCountEx()+g_ServerConfig.GT.nLoginAuthTimeout;
    if(!CInternalMessageHandler::GetInstance().DoMSEnterGate(id)) session->pSocketSession->Close();
}
