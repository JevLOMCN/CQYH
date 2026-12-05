package  ActionScript3.UndergroundTrade
{
	import flash.display.MovieClip;
	import ActionScript3.MyPanel;
	import ActionScript3.ItemSlot.MyItemSlot;
	import scaleform.clik.controls.TextInput;
	import flash.text.TextField;
	import scaleform.clik.controls.Button;
	import flash.events.MouseEvent;
	import flash.external.ExternalInterface;
	
	
	public class UTSellPanel extends MyPanel 
	{
		public var sell_itemslot_mc:MyItemSlot;
		public var sellprice_inputtxt_mc:TextInput;
		public var realbidprice_txt_mc:TextField;
		public var mintax_txt_mc:TextField;
		public var selltimelimit_txt_mc:TextField;
		public var tradetax_txt_mc:TextField;
		public var desc_txt_mc:TextField;
		public var ok_btn_mc:Button;
		
		public function UTSellPanel()
		{
			// constructor code
		}
		
		override protected function configUI():void
		{
			trace("----------------UTSellPanel::configUI");
			
			super.configUI();
			
			InitData();
			
			ExternalInterface.call("ASRegisterUTSellPanel", this);
		}		
		
		private function InitData():void
		{
			if(null != sellprice_inputtxt_mc)
				sellprice_inputtxt_mc.text = "0";
				
			if(null != ok_btn_mc)
			{
				ok_btn_mc.label = "Confirm";
				ok_btn_mc.addEventListener(MouseEvent.CLICK, OnOKClick);
			}
			
			if(null != desc_txt_mc)
				desc_txt_mc.text = "1. Enter a price in the sale price field to start the auction. A transaction tax will be deducted upon a successful sale.\n2. If the actual bid price exceeds the sale price, the buyer covers the difference.\n3. Once listed, the price cannot be modified and the auction cannot be canceled. Please enter the price carefully.\n4. When the auction ends, the highest bidder receives the gear and the gold (minus tax) is sent via mail. Unsold gear is returned.";
		}
		
		function OnOKClick():void
		{
			
		}
	}
	
}
