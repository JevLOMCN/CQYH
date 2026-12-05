package ActionScript3.Battle{
	import ActionScript3.ItemSlot.IconSlot
	//import ActionScript3.MyPanel;
	import flash.display.MovieClip;
	import scaleform.clik.core.UIComponent;
	import flash.text.TextField;
	import scaleform.clik.controls.Button;
	import flash.events.MouseEvent;
	import flash.events.Event;
	import flash.external.ExternalInterface;
	import scaleform.clik.controls.RadioButton;
	import scaleform.clik.controls.UILoader;
	
	public class BattleFreeSelect extends UIComponent
	{
		//Battleground map
		public var BattleNameTf:TextField;
		//Battleground map
		public var BtlPicImgLoder:UILoader;
		//Battleground description
		public var BtlDescTf:TextField;
		//Item rewards
		public var BtlAwardItemsIcon0:IconSlot;
		//EXP reward
		public var BtlAwardExpTf:TextField;
		
		override protected function configUI():void
		{
			trace("------BattleFreeSelect  super.configUI:");
			super.configUI();
		}
	}
}