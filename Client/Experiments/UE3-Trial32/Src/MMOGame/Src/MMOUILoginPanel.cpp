#include "stdafx.h"
#include "MMOGameUIClasses.h"
#include "MMOFacade.h"
#include "attribute_def.h"
#include "ClientActionConditionCheck.h"
#include "LoginBase.h"
#include "MMOMsgBoxManager.h"
#include "MMOLoginManager.h"
#include "WebHtmlManager.h"
#include "../Launch/SDOLogin.h"

IMPLEMENT_CLASS(UMMOUILoginPanel);

IMPLEMENT_CLASS(USeqAct_HideSDOLogin);
IMPLEMENT_CLASS(USeqAct_ShowSDOLogin);

extern bool g_isSDOLogin;
bool g_isFirstLogin = true; 

// Re-applies the login form focus a few moments after a dialog closes. The dialog's own close
// handling runs after our callback and takes focus away again, so a one-shot call is too early.
class FLoginFocusTicker : public FTickableObject
{
public:
	FLoginFocusTicker() : Panel(NULL), Shots(0), Elapsed(0.f) {}

	void Schedule(UMMOUILoginPanel* InPanel)
	{
		Panel = InPanel;
		Shots = 3;
		Elapsed = 0.f;
	}

	virtual void Tick(FLOAT DeltaTime)
	{
		if(Shots <= 0 || !Panel)
		{
			return;
		}
		Elapsed += DeltaTime;
		if(Elapsed >= 0.25f)
		{
			Elapsed = 0.f;
			Shots--;
			if(MMO::GetCurrentGameState()==EGameState_Login && MMOMsgBoxManager::getSingleton().GetMsgNumByType(EMsgboxType_Modal)==0)
			{
				Panel->eventCallResetFocus();
			}
			else
			{
				Shots = 0;
			}
		}
	}

	virtual UBOOL IsTickable() const { return Shots > 0; }
	virtual UBOOL IsTickableWhenPaused() const { return TRUE; }

private:
	UMMOUILoginPanel* Panel;
	INT Shots;
	FLOAT Elapsed;
};
static FLoginFocusTicker* GLoginFocusTicker = NULL;

extern TCHAR g_sdoLoginIP[MAX_PATH];
extern INT g_sdoLoginPort;
extern BYTE g_loginServerGroup;
static UBOOL FromClassicLauncher(){return ParseParam(appCmdLine(),TEXT("CQYHLauncher"));}
class FLauncherEntry : public FTickableObject
{
    DWORD Since;
    INT Stage, Prev, LastCount;
    UBOOL Probe;
    void Note(const char* label,INT state,INT count){
        if(!Probe)return;
        FILE* f=_wfopen(L"CQYHLayout_login.tsv",state==-1?L"wb":L"ab");
        if(f){fprintf(f,"%lu\t%s\t%d\t%d\n",GetTickCount(),label,state,count);fclose(f);}
    }
    void Leave(INT state,INT count){
        Note("return-launcher",state,count);Stage=9;
        SetEnvironmentVariableW(L"CQYH_UE3_TICKET",NULL);
        appRequestExit(FALSE);
    }
public:
    FLauncherEntry():Since(GetTickCount()),Stage(0),Prev(-1),LastCount(-1),
        Probe(ParseParam(appCmdLine(),TEXT("CQYHLocalEntry")) && ParseParam(appCmdLine(),TEXT("CQYHLayoutProbe"))){
        Note("launcher",-1,0);
    }
    virtual UBOOL IsTickable() const{return Stage<9;}
    virtual UBOOL IsTickableWhenPaused()const{return TRUE;}
    virtual void Tick(FLOAT DeltaTime){
        AMMOPlayerController* pc=MMOFacade::getSingleton().GetMainController();
        UMMOUIManager* ui=MMOUI::GetUIManager();
        if(!pc||!ui)return;
        const INT state=MMO::GetCurrentGameState(),count=pc->RoleList.Num();
        const DWORD elapsed=GetTickCount()-Since;
        if(state==EGameState_InGame && Prev!=state && FromClassicLauncher()){
            MMOFacade::ShowMouseCursor(TRUE);
            MMOFacade::SetMouseCursor(EMC_Arrow);
            ULocalPlayer* local=Cast<ULocalPlayer>(pc->Player);
            if(local && local->ViewportClient)local->ViewportClient->ForceUpdateMouseCursor(TRUE);
        }
        if(Probe && state==EGameState_InGame){
            static DWORD last=0;static INT frames=0;
            if(frames<150 && (!last || GetTickCount()-last>2000)){
                // Test only the temporary QA character. Exercise normal viewport input in both directions.
                if(ParseParam(appCmdLine(),TEXT("CQYHWheelTest")) && ParseParam(appCmdLine(),TEXT("CQYHWorldPreview")) &&
                   (frames==10 || frames==13) && GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
                {
                    const FName key=frames==10?KEY_MouseScrollUp:KEY_MouseScrollDown;
                    GEngine->GameViewport->InputKey(GEngine->GameViewport->Viewport,0,key,IE_Pressed);
                    GEngine->GameViewport->InputKey(GEngine->GameViewport->Viewport,0,key,IE_Released);
                }
                last=GetTickCount();
                AMMOPlayerCamera* cam=Cast<AMMOPlayerCamera>(pc->PlayerCamera);
                FILE* f=_wfopen(L"CQYHLayout_world.tsv",frames?L"ab":L"wb");
                if(f){
                    fprintf(f,"%lu\t%d\t%d\t%d\t%.3f\t%.3f\t%.2f\t%.2f\t%.2f\t%d\n",last,frames,(INT)M_MMO_HD,(INT)GSystemSettings.AutoFPSLevel,cam?cam->DistanceRatio:-1.f,cam?cam->TargetDistancePullPercent:-1.f,cam?cam->NearCameraDistance:0.f,cam?cam->FarCameraDistance:0.f,cam?cam->GetCurrentDistance():0.f,pc->GameKeyEventProcessor?1:0);
                    fclose(f);
                }
                if(frames<4 || frames%10==0){
                    CURSORINFO ci={};ci.cbSize=sizeof(ci);
                    if(::GetCursorInfo(&ci)){
                        FILE* c=_wfopen(L"CQYHLayout_pointer.tsv",frames?L"ab":L"wb");
                        if(c){fprintf(c,"%lu\t%d\t%d\t%d\n",last,frames,(INT)(ci.flags&CURSOR_SHOWING),(INT)(ci.hCursor!=NULL));fclose(c);}
                    }
                }
                ++frames;
            }
        }
        if(state!=Prev||count!=LastCount){Note("state",state,count);Prev=state;LastCount=count;}
        if(state==EGameState_Login){
            UMMOUILoginPanel* panel=Cast<UMMOUILoginPanel>(ui->FindUIPanel(ui->Panel_Login_User));
            if(panel && panel->GFXPlayer && panel->GetBool(TEXT("visible")))panel->SetVisible(FALSE);
            if(Stage>=2 || elapsed>25000){Leave(state,count);return;}
            if(Stage==0 && elapsed>=500){
                if(!g_sdoLoginIP[0]||g_sdoLoginPort!=8701 ||
                   GetEnvironmentVariableW(L"CQYH_UE3_TICKET",NULL,0)!=33 ||
                   (Probe && wcscmp(g_sdoLoginIP,L"10.0.144.46"))){
                    Leave(state,count);return;
                }
                Stage=1;Since=GetTickCount();g_loginServerGroup=1;
                Note("ticket-submit",state,count);
                pc->LoginGame(FString(g_sdoLoginIP),g_sdoLoginPort,TEXT(""),TEXT(""));
            }
            return;
        }
        if(Stage==1 && state==EGameState_Selecting){Stage=2;Since=GetTickCount();Note("select-ready",state,count);return;}
        if(!Probe)return;
        if(state==EGameState_Selecting && count==1 && Stage>=2 && Stage<=3){
            UMMOUISelectRolePanel* panel=Cast<UMMOUISelectRolePanel>(ui->FindUIPanel(ui->Panel_Login_Select));
            if(!panel)return;
            if(Stage==2 && elapsed>=2000){
                Stage=3;Since=GetTickCount();Note("select",state,count);panel->SelectRole(0);
            }else if(Stage==3 && elapsed>(ParseParam(appCmdLine(),TEXT("CQYHWorldPreview"))?3500:9500)){
                SetEnvironmentVariableW(L"CQYH_TEMP_FRAME",NULL);
                Stage=4;Since=GetTickCount();Note("enter",state,count);panel->EnterGame(0);
            }else if(Stage==3 && elapsed>6500)SetEnvironmentVariableW(L"CQYH_TEMP_FRAME",L"selection");
        }else if(Stage==4 && state==EGameState_InGame){
            Stage=5;Since=GetTickCount();Note("in-game",state,count);
        }else if(Stage==5 && state==EGameState_InGame && elapsed>15000){
            Stage=6;Note("in-game-15s",state,count);
        }else if(Stage==5 && state==EGameState_InGame && elapsed>4500 && ParseParam(appCmdLine(),TEXT("CQYHWorldPreview"))){
            SetEnvironmentVariableW(L"CQYH_TEMP_FRAME",L"world");
        }
    }
};
static FLauncherEntry* LauncherEntry=NULL;
void UMMOUILoginPanel::Init()
{
	Super::Init();
    if(FromClassicLauncher()){
        SetVisible(FALSE);
        if(!LauncherEntry)LauncherEntry=new FLauncherEntry;
        return;
    }
    TArray<FString> ipNameList = LoginBase::getSingleton().GetLoginIPNameList();

	FString strServerList = TEXT("");
	for( INT i = 0; i< ipNameList.Num(); i++)
	{
		strServerList = strServerList + *ipNameList(i) + TEXT("=");
	}
	eventCallSetServerList(strServerList);


// 	UMMOSplashGFXPlayer *p = Cast<UMMOSplashGFXPlayer>(MMOUI::GetUIManager()->FindMoviePlayer(MMOUI::GetUIManager()->MoviePlayer_Login));
// 	if(p)
// 	{
// 		p->GetVariableObject(TEXT("root"))->SetBool("visible",FALSE);
// 	}

	if(g_isSDOLogin)
	{
		eventCallShowLoginInputBoxes(FALSE);
	}

	TArray<EGameEvent> evts;
	evts.AddItem(GameEvent_ShowLoginSetUp);
	evts.AddItem(GameEvent_ShowLoginInputBox);
	evts.AddItem(GameEvent_GetMessageAck);
	EventAdapter = new TGameEventAdapter<UMMOUILoginPanel>(this, evts);
	
}

void UMMOUILoginPanel::ShowFreePkDlg()
{
    if(FromClassicLauncher()){SetVisible(FALSE);return;}

	//warnf(NAME_Warning, TEXT("!!!! UMMOUILoginPanel::ShowFreePkDlg !!!!"));

	static UBOOL bFirst = TRUE;
	if(bFirst)
	{

		extern bool g_isSDOLogin;
		if(g_isSDOLogin)
		{
			//extern void HideSDOLoginDialogWnd();
			HideSDOLoginDialogWnd();	
		}
		else
		{
			eventCallShowLoginInputBoxes(FALSE);
		}
		eventCallShowLoginSetup(FALSE);

		FScriptDelegate funOk(EC_EventParm);
		funOk.FunctionName = TEXT("funOk");
		funOk.Object = this;
		FScriptDelegate funCancel(EC_EventParm);
		funCancel.FunctionName = TEXT("funCancel");
		funCancel.Object = this;
		UGFxObject* obj = MMOMsgBoxManager::getSingleton().AddModalMessageBox(TEXT("\x672c\x533a\x5141\x8bb8\x81ea\x7531\x653b\x51fb\x3002\x8bf7\x9075\x5b88\x6e38\x620f\x89c4\x5219\xff0c\x6587\x660e\x6e38\x620f\x3002\x662f\x5426\x540c\x610f\x8fdb\x5165\x81ea\x7531\x653b\x51fb\x533a\xff1f"),0,funOk,funCancel);
		
		TArray<struct FASValue> asFunArgs;
		FASValue asTitleName(EC_EventParm);
		asTitleName.Type = AS_String;
		asTitleName.S = TEXT("\x63d0\x793a");
		asFunArgs.AddItem( asTitleName );
		if(obj) obj->Invoke( TEXT("SetWindowTitle"), asFunArgs );

		bFirst = FALSE;
	}
	else
	{
		if(g_isSDOLogin)
		{
			//extern void ShowLoginDialog();
			ShowLoginDialog();
		}
	}
}


void UMMOUILoginPanel::PostOnShow(UBOOL v)
{
	Super::PostOnShow(v);
	if(v==TRUE){
		
		LoginBase::getSingleton().CreateListRoleIni();
		LoginBase::getSingleton().IsFromLogin = TRUE;
		MMO::ActiveKismetRemoteEvent(TEXT("Login_Loop"));
//--		MMO::ActiveKismetRemoteEvent(TEXT("StopAll"));
//		MMO::ActiveKismetRemoteEvent(TEXT("2"));

//		eventCallEffectshow();
		eventCallUpdateUser(MMOFacade::getSingleton().GetMainController()->SaveUserName);

		if(g_isFirstLogin)
		{
			eventCallPlayLogo();
		}
		else
		{

			if(MMOMsgBoxManager::getSingleton().GetMsgNumByType(EMsgboxType_Modal)==0)
			{
				//extern void ShowSDOLoginDialogWnd(bool bForce);
				ShowSDOLoginDialogWnd(true);
			}
			
		}
		eventCallResetFocus();
	}
}

void UMMOUILoginPanel::funCancel()
{
	MMOFacade::getSingleton().GetMainController()->ConsoleCommand(TEXT("exit"));
}

void UMMOUILoginPanel::funOk()
{
	extern bool g_isSDOLogin;
	if(g_isSDOLogin)
	{
		//extern void ShowLoginDialog();
		ShowLoginDialog();	
		g_isFirstLogin = false;
	}
	else
	{
		eventCallShowLoginInputBoxes(TRUE);
	}
	eventCallShowLoginSetup(TRUE);

}

void UMMOUILoginPanel::OnFocusGained()
{
	if(!g_isSDOLogin){
		eventCallResetFocus();
	}
}

void UMMOUILoginPanel::OnFocusLost()
{

}


extern BYTE g_loginServerGroup;
extern TCHAR g_sdoLoginIP[MAX_PATH];
extern INT g_sdoLoginPort;

void UMMOUILoginPanel::LoginGame( class UGFxObject* loginData ) 
{

	if(loginData==NULL)return;

	FString strUser		= loginData->GetString(TEXT("name"));
	FString strPassword = loginData->GetString(TEXT("pwd"));
	FString strServer	= loginData->GetString(TEXT("ip"));
	FString loginIP		= TEXT("");
	FString groupNumb = loginData->GetString(TEXT("groupNumb"));
	g_loginServerGroup = (BYTE)appAtoi(*groupNumb);

	debugf(TEXT("****** g_loginServerGroup:%s"), *groupNumb);

	if(strUser==TEXT(""))
	{
		FScriptDelegate funNone(EC_EventParm);
		MMOMsgBoxManager::getSingleton().AddModalMessageBox(MMOUI::ParseLocalizedPropertyPath(TEXT("MMOGame.MsgBox.text10")),0,funNone,funNone,FALSE);
		//class'MMOUIManager'.static.AddModalMessageBox( ParseLocalizedPropertyPath("MMOGame.MsgBox.text10") , 0 ,none ,none,false);
		return;
	}

	// oscar@snda If an IP was passed on the command line, do not select from the list
	FString ipString;
	if(Parse(appCmdLine(), TEXT("-ip="), ipString, FALSE))
	{
		loginIP = g_sdoLoginIP;
	}
	else
	{
		LoginBase::getSingleton().GetIPSelected(strServer,loginIP);
	}

	if( strServer.Len()>0  )
	{
		MMOFacade::getSingleton().GetMainController()->SaveUserName = strUser;
		MMOFacade::getSingleton().GetMainController()->SaveConfig();
	}

	g_isFirstLogin = false;
	const INT endpointPort = (ipString.Len() && g_sdoLoginPort>0 && g_sdoLoginPort<=65535)
        ? g_sdoLoginPort : LoginBase::getSingleton().GetLoginPort();
    MMOFacade::getSingleton().GetMainController()->LoginGame(loginIP,endpointPort,strUser,strPassword);
}



void UMMOUILoginPanel::ASOpenSystemSetting()
{
	MMOUI::GetUIManager()->ShowPanelEx(MMOUI::GetUIManager()->Panel_OptionConfig,TRUE, "");
}

void UMMOUILoginPanel::ASGameRecharge()
{
	//HideSDOLoginDialogWnd();
	//WebHtmlManager::getSingleton().OpenRechargeYuanBao();
	WebHtmlManager::getSingleton().OpenRechargeYuanBaoByIE();
}

void UMMOUILoginPanel::ASPlayCGBik()
{
	MMO::ActiveKismetRemoteEvent(TEXT("Play_Bik"));
}

void USeqAct_ShowSDOLogin::Activated()
{
	Super::Activated();
	ShowSDOLoginDialogWnd(true);
}


void USeqAct_HideSDOLogin::Activated()
{
	Super::Activated();
	HideSDOLoginDialogWnd();
}

void UMMOUILoginPanel::ASQuitGame()
{
	MMOFacade::getSingleton().GetMainController()->ConsoleCommand(TEXT("exit"));
}

void UMMOUILoginPanel::OnNativeGameEvent(struct MMOGameEvent* evt)
{
	Super::OnNativeGameEvent(evt);

	switch(evt->GetEventType())
	{	
	case GameEvent_ShowLoginSetUp:
		{
			MMOGameEvent_Login_ShowSetUp* e = (MMOGameEvent_Login_ShowSetUp*)evt;
			eventCallShowLoginSetup(e->show);
		}
		break;
	case GameEvent_ShowLoginInputBox:
		{
			MMOGameEvent_Login_ShowInputBox* e = (MMOGameEvent_Login_ShowInputBox*)evt;
			eventCallShowLoginInputBoxes(e->show);
		}
		break;
	case GameEvent_GetMessageAck:
		{
			if(g_isSDOLogin && MMO::GetCurrentGameState()==EGameState_Login)
			{
				if(MMOMsgBoxManager::getSingleton().GetMsgNumByType(EMsgboxType_Modal)==0)
				{
					//extern void ShowSDOLoginDialogWnd(bool bForce);
					ShowSDOLoginDialogWnd(true);
				}
			}
			else if(!g_isSDOLogin && MMO::GetCurrentGameState()==EGameState_Login)
			{
				// Dialog dismissed (e.g. the free PvP notice): put the cursor back in the login form.
				// The script focuses the password box when a saved account name was filled in,
				// otherwise the account name box.
				if(MMOMsgBoxManager::getSingleton().GetMsgNumByType(EMsgboxType_Modal)==0)
				{
					if(!GLoginFocusTicker)
					{
						GLoginFocusTicker = new FLoginFocusTicker();
					}
					GLoginFocusTicker->Schedule(this);
				}
			}
		}
	}
}

//---------------------------------------------------------------------------------------------------------------
void UMMOUILoginPanel::EnterScene()
{
}
void UMMOUILoginPanel::ChangeScene()
{
}
void UMMOUILoginPanel::EnterLogin()
{
    if(FromClassicLauncher()){SetVisible(FALSE);return;}

}