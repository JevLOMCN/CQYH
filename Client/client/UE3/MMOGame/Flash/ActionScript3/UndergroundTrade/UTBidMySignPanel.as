package ActionScript3.UndergroundTrade 
{
	import flash.external.ExternalInterface;
	import flash.display.MovieClip;
	import ActionScript3.MyPanel;
	import ActionScript3.ItemSlot.MyItemSlot;
	import flash.text.TextField;
	import scaleform.clik.controls.Button;
	import flash.events.MouseEvent;
	import scaleform.clik.controls.TextInput;
	
	
	public class UTBidMySignPanel extends MyPanel
	{
		public var bidobject_itemslot_mc:MyItemSlot;
		public var currprice_txt_mc:TextField;
		public var pricemybid_txt_mc:TextField;
		public var realusegold_txt_mc:TextField;
		public var discountrate_txt_mc:TextField;
		public var autobid_checkbtn_mc:Button;
		public var maxmybid_input_mc:TextInput;
		public var desc_txt_mc:TextField;
		public var gold_txt_mc:TextField;
		public var bid_btn_mc:Button;
		
		public function UTBidMySignPanel()
		{
			// constructor code
		}
		
		override protected function configUI():void
		{
			trace("----------------UTBidPanel::configUI");
			
			super.configUI();
			
			InitData();
			
			ExternalInterface.call("ASRegisterUTBidMySignPanel", this);
		}		
		
		private function InitData():void
		{
			if(null != autobid_checkbtn_mc)
			{
				autobid_checkbtn_mc.label = "Auto-Bid";
				autobid_checkbtn_mc.addEventListener(MouseEvent.CLICK, OnAutoBidClick);
			}
			
			if(null != desc_txt_mc)
				desc_txt_mc.text = "1. Bidding on gear with your own signature grants a discount; actual gold deducted is less than the bid price.\n2. With Auto-Bid enabled, when someone outbids you, the system automatically raises your bid by 5% until another bid exceeds your max bid.\n3. Upon winning the auction, any excess from your max bid will be refunded.";
			
			if(null != maxmybid_input_mc)
				maxmybid_input_mc.editable = false;
				
			if(null != bid_btn_mc)
			{
				bid_btn_mc.label = "Bid";
				bid_btn_mc.addEventListener(MouseEvent.CLICK, OnBidClick);
			}
		}
		
		function OnAutoBidClick()
		{
			if(null != autobid_checkbtn_mc)
				autobid_checkbtn_mc.selected = !autobid_checkbtn_mc.selected;
			if(null != maxmybid_input_mc)
			{
				if(autobid_checkbtn_mc.selected)
					maxmybid_input_mc.editable = true;
				else
					maxmybid_input_mc.editable = false;
			}
		}
		
		function OnBidClick():void
		{
			
		}
	}
	
}
