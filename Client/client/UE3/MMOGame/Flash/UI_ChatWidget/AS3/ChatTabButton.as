package UI_ChatWidget.AS3 {
	
	import scaleform.clik.core.UIComponent;
	import scaleform.clik.controls.CheckBox;
	import flash.events.MouseEvent;
	import flash.external.ExternalInterface;
	
	public class ChatTabButton extends UIComponent {
		
		public var tipsHtml:String;
		override protected function configUI():void
		{
			super.configUI();
		}
		
		// Update checkbox checked states (all checked by default)
		public function updateTAbCheckBox(dat:Array):void
		{
			var i:int=0;
			for(i=0;i<7;i++)
			{
				var btn:CheckBox=this.getChildByName("radioBtn_"+i) as CheckBox;
				var obj:Boolean=dat[i];
				if(btn)
				{
					btn.addEventListener(MouseEvent.ROLL_OVER,overHandler);
				    btn.addEventListener(MouseEvent.ROLL_OUT,outHandler);
					btn.selected=obj;
				}
			}
		}
		
		private function overHandler(evt:MouseEvent):void
		{
			var btn:CheckBox=evt.currentTarget as CheckBox;
			var str:String="MMOGame.Chat.ShowChannel";
			if(btn && btn.selected==true)
			{
				str="MMOGame.Chat.HideChannel";
			}
			ExternalInterface.call("ASGetStringByID",this,"tipsHtml",str);
			ExternalInterface.call("ASShowTips_PlainText",this );
		}
		
	    private function outHandler(evt:MouseEvent):void
		{
			ExternalInterface.call("ASHideTips_PlainText",this );
		}
		
		public function clear():void
		{// Clear effects
			
		}
	}
	
}
