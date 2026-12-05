package UI_FBEndAll.FBEndAllAS3
{
	import scaleform.clik.controls.Button;
	import flash.text.TextField;
	import ActionScript3.MyPanel;
	import flash.external.ExternalInterface;
	import flash.events.Event;
	import flash.events.TimerEvent;
	import flash.utils.Timer;
	import flash.utils.getTimer;
	
	public class FBBattleComfirmPanel extends MyPanel
	{
		public var tF_timeCounter:TextField;
		//public var bt_playAgain:Button;
		//
		public var bt_backFBSummary:Button;
		public var bt_closeFBui:Button;
		//public var bt_backFBAward:Button;
		public var bt_leave:Button;
		
		//
		var bUIOpened:Boolean;
		static var MAX_LEAVE_TIME:uint = 120000;
		//public var timeLeft:Number = MAX_LEAVE_TIME;
		public var timerCountDown:Timer = new Timer(1000);
		
		public var BeginTime:uint;
		public var CurTime:uint;
		public var TotalTimeInMiniSec:uint = MAX_LEAVE_TIME;
		var IsInitTime:Boolean = false;
		
		override protected function configUI():void
		{
			super.configUI();
			//
			//bt_playAgain.label = "Retry Dungeon";
			//bt_playAgain.addEventListener( "click", PlayAgain );
			//
			bt_leave.label = "Leave Dungeon";
			bt_leave.addEventListener( "click", LeaveFB );
			//
			bt_backFBSummary.label = "View Dungeon Rating";
			bt_backFBSummary.addEventListener( "click", BackToSummary );
			bt_backFBSummary.visible = false;
			//bt_backFBAward.label = "View Dungeon Draw";
			//bt_backFBAward.addEventListener( "click", BackToAward );
			//bt_backFBAward.visible = !bt_backFBSummary.visible;
			//
			//bt_closeFBui.label = "Close Draw UI";
			//bt_closeFBui.addEventListener( "click", CloseFBui );
			bt_closeFBui.label = "Hide Dungeon Rating";
			bt_closeFBui.addEventListener( "click", HideFBui );
			bt_closeFBui.visible = true;
			//
			bUIOpened = true;
			IsInitTime = false;
			//
			ExternalInterface.call( "RegisterFBBattleComfirm", this );
		}
		//
		public function StartCloseCountDown( LeftTime:int )
		{
			TotalTimeInMiniSec = LeftTime;
			
			BeginTime = getTimer();
			CurTime = BeginTime;
			
			tF_timeCounter.text = (int)( (TotalTimeInMiniSec + 999 ) / 1000 ) + "s";
			
			if( !IsInitTime ){
				IsInitTime = true;
				timerCountDown.addEventListener(TimerEvent.TIMER, timerHandle);
			}
			timerCountDown.start();
		}
		//
		function timerHandle()
		{
			CurTime = getTimer();
			var leftTime:int = (Number)( TotalTimeInMiniSec - CurTime + BeginTime + 999 ) / 1000;
			
			if (leftTime <= 0 )
			{
				leftTime = 0;
				StopAndHideFB();
				//LeaveFB();
			}
			
			tF_timeCounter.text = leftTime + "s";
		}
		//
		function PlayAgain()
		{
			ExternalInterface.call( "WantPlayFbAgain" );
		}
		// leave this script
		function LeaveFB()
		{
			ExternalInterface.call( "LeaveFB" );
		}
		public function StopAndHideFB()
		{
			timerCountDown.stop();
			visible = false;
		}
		// back to the battle summary UI
		function BackToSummary()
		{
			//ToggleSummaryAndAward();
			ExternalInterface.call( "HideFBAward" );
			ExternalInterface.call( "ReviewFBSummary" );
			bUIOpened = true;
			//bt_closeFBui.visible = bUIOpened;
			bt_backFBSummary.visible = false;
		}
		function HideFBui()
		{
			ExternalInterface.call( "HideFBAward" );
			ExternalInterface.call( "HideFBSummary" );
			bUIOpened = false;
			bt_closeFBui.visible = bUIOpened;
			bt_backFBSummary.visible = true;
		}
		/*
		function BackToAward()
		{
			ToggleSummaryAndAward();
			ExternalInterface.call( "HideFBSummary" );
			ExternalInterface.call( "OpenFBAward" );
			bUIOpened = true;
		}
		function ToggleSummaryAndAward()
		{
			bt_backFBSummary.visible = !bt_backFBSummary.visible;
			bt_backFBAward.visible = !bt_backFBAward.visible;
			if( bt_backFBSummary.visible ){
				bt_closeFBui.label = "Close Draw UI";
			}
			//
			if( bt_backFBAward.visible ){
				bt_closeFBui.label = "Close Score UI";
			}
		}
		function CloseFBui()
		{
			if( bt_backFBSummary.visible ){
				if( bUIOpened ){
					ExternalInterface.call( "HideFBAward" );
					bt_closeFBui.label = "Open Draw UI";
				}
				else{
					ExternalInterface.call( "OpenFBAward" );
					bt_closeFBui.label = "Close Draw UI";
				}
			}
			//
			if( bt_backFBAward.visible ){
				if( bUIOpened ){
					ExternalInterface.call( "HideFBSummary" );
					bt_closeFBui.label = "Open Score UI";
				}
				else{
					ExternalInterface.call( "OpenFBSummary" );
					bt_closeFBui.label = "Close Score UI";
				}
			}
			//
			bUIOpened = !bUIOpened;
		}
		*/
	}
}

