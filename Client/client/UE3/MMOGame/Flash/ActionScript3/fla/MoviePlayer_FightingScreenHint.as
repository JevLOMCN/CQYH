package ActionScript3.fla
{
	import UI_FightingScreenHint.FightingScreenHintAS3.FightingScreenHintPanel;
	import UI_FightingScreenHint.FightingScreenHintAS3.ScreenPopUpBoxMsg;
	
	//import flash.utils.getTimer;
	
	public class MoviePlayer_FightingScreenHint extends MoviePlayerBase
	{
		public var FightingScreenHint_mc:FightingScreenHintPanel;
		public var ScreenPopUpBoxMsgAOGMc:ScreenPopUpBoxMsg;
		
		override protected function configUI():void
		{
			super.configUI();
			
			ScreenPopUpBoxMsgAOGMc.visible = false;
			//ScreenPopUpBoxMsgAOGMc.UCSetMsgInfo( 1, "Learned Skill", "Awesome Skill", "0.TGA", "");
			//ScreenPopUpBoxMsgAOGMc.UCSetMsgInfo( 2, "You have obtained ", "Active Skill Slot Unlocked", "", "Key 1");
			//ScreenPopUpBoxMsgAOGMc.UCSetMsgInfo( 3, "Multi-Shot", "Reached Level 2", "0.TGA", "");
			//ScreenPopUpBoxMsgAOGMc.UCSetMsgInfo( 6, "Cleared", "XXX Dungeon Difficulty", "", "" );
			//trace( "----------------Begin Time:", getTimer() );
		}				
	}
}