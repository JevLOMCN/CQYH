package ActionScript3.Widget{
	import ActionScript3.MyItemSlot;
	import ActionScript3.MyItemSlotShow;
	import ActionScript3.MyPanel;
	import flash.text.TextField;
	import scaleform.clik.controls.Button;
	import flash.events.MouseEvent;
	import flash.events.Event;
	import flash.external.ExternalInterface;
	
	public class UnEnhancePanel extends MyPanel
	{
		public var unEnhanceItem_mc:MyItemSlot;
		//Auxiliary material icon
		public var unMatAuxiliary_mc:MyItemSlot;
		//Clear enhancement fee
		public var tf_mnyUnenhance:TextField;
		//Current enhancement level
		public var tf_curDegree2:TextField;
		//Max enhancement level
		public var tf_maxDegree2:TextField;
		//Cancel enhancement button
		public var btn_unEnhance:Button;
		//
		override protected function configUI():void
		{
			super.configUI();
			unEnhanceItem_mc.itemSlotBg.visible = false;
			//unMatAuxiliary_mc.itemSlotBg.visible = false;
			btn_unEnhance.textField.text = "Gear Revert";
			btn_unEnhance.addEventListener( "click", UnEnhanceItem );
		}

		function UnEnhanceItem()
		{
			ExternalInterface.call( "UnEnhanceItem" );
		}

	}
}