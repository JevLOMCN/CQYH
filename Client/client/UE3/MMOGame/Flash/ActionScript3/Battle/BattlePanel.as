package ActionScript3.Battle{
	import ActionScript3.MyItemSlotShow;
	import ActionScript3.MyPanel;
	import flash.text.TextField;
	import scaleform.clik.controls.Button;
	import flash.events.MouseEvent;
	import flash.events.Event;
	//import scaleform.clik.events.ButtonEvent;
	import flash.external.ExternalInterface;
	import scaleform.clik.controls.RadioButton;
	import scaleform.clik.controls.UILoader;
	import ActionScript3.Battle.BattleRandomSelect;
	import ActionScript3.Battle.BattleFreeSelect;
	import ActionScript3.MyItemSlotShow;

	public class BattlePanel extends MyPanel
	{
		//Drag button
		public var BtnDragBattlePanel:Button;
		//Enterable first
		public var BtlQuickSelectBtn:Button;
		
		//Battleground selection button
		public var BtlBtns0:RadioButton;
		public var BtlBtns1:RadioButton;
		
		//Random battleground
		public var RandomSelect_mc:BattleRandomSelect;
		//Custom battleground
		public var FreeSelect_mc:BattleFreeSelect;
		
		//Raid/Team join
		public var BtlTeamJoinBtn:Button;
		//Solo join
		public var BtlSingleJoinBtn:Button;
		//Away
		public var BtlLeaveBtn:Button;
		
		//
		public var IsRandomMode:Boolean;
		
		override protected function configUI():void
		{
			super.configUI();
			
			ExternalInterface.call( "RegisterPVPBattle", this );
			
			BtlQuickSelectBtn.addEventListener( MouseEvent.CLICK, QuickSelectBattle );
			
			BtlBtns0.addEventListener( MouseEvent.CLICK, function _SelectBattle(e:Event){ SelectBattle(e,0);} );
			BtlBtns1.addEventListener( MouseEvent.CLICK, function _SelectBattle(e:Event){ SelectBattle(e,1);} );
			
			//BtlTeamJoinBtn.label = "Party Join";
			BtlTeamJoinBtn.addEventListener( "click", TeamJoin );
			
			//BtlSingleJoinBtn.label = "Solo Join";
			BtlSingleJoinBtn.addEventListener( "click", SingleJoin );
			
			//BtlLeaveBtn.label = "Leave Queue";
			BtlLeaveBtn.addEventListener( "click", Leave );
			
			//
			ResetPanel();
		}
		//
		public function ResetPanel()
		{
			IsRandomMode = false;
			
			RandomSelect_mc.visible = false;
			FreeSelect_mc.visible = true;
		}
		//
		public function SetActive( isActive:Boolean )
		{
			if( isActive ){
				//SetPanelDrag( BtnDragBattlePanel );
				visible = true;
			}
			else{
				//SetPanelDrag( null );
				visible = false;
			}
		}
		//
		function QuickSelectBattle( e:Event )
		{
			/*
			if( !IsRandomMode ){
				SetBattlePanelMode( true );
			}
			*/
			
			ExternalInterface.call( "ASQuickSelectBattle" );
			//trace("RandomSelect_mc.visible :" + RandomSelect_mc.visible);
			//trace("FreeSelect_mc.visible :" + FreeSelect_mc.visible);
		}
		//
		function SelectBattle( e:Event, idx:int )
		{
			/*
			if( IsRandomMode ){
				SetBattlePanelMode( false );
			}
			*/
			
			ExternalInterface.call( "ASSelectBattle", idx );
		}
		//
		public function SetBattlePanelMode( isRandomSelect:Boolean )
		{
			IsRandomMode = isRandomSelect;
			
			RandomSelect_mc.visible = IsRandomMode;
			FreeSelect_mc.visible = !IsRandomMode;
		}
		//
		function TeamJoin( e:Event )
		{
			ExternalInterface.call( "ASTeamJoinBattle" );
		}
		//
		function SingleJoin( e:Event )
		{
			ExternalInterface.call( "ASSingleJoinBattle" );
		}
		//
		function Leave( e:Event )
		{
			ExternalInterface.call( "ASLeaveBattle" );
		}
		//
		public function UCFlashRandomBattleList( battlesData:Array):void
		{
			RandomSelect_mc.updateBattlesList( battlesData );
			//BattlePanel.UCFlashRandomBattleList( battlesData );
		}
		//
		public function UCSetBattlePanelMode( isRandom:Boolean ):void
		{
			//ExternalInterface.call( "ASTrace", "UCSetBattlePanelMode called" );
			SetBattlePanelMode( isRandom );
		}
	}
}