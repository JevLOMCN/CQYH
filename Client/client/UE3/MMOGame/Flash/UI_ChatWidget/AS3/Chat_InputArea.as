package UI_ChatWidget.AS3 {
	
	import flash.display.MovieClip;
	import scaleform.clik.controls.Button;
	import flash.text.TextField;
	import scaleform.clik.controls.RadioButton;
	import flash.events.MouseEvent;
	import flash.external.ExternalInterface;
	import flash.events.Event;
	
	
	public class Chat_InputArea extends MovieClip {
		
		public var enter_mc:Button;
		public var FaceButton_mc:Button;
		public var NewInput_mc:ChatTextField;
		public var defaultTxt:TextField;
		public var channelTxt:MovieClip;
		
		public var tipsHtml:String;
		public var ChannelArr:Array;
		public function Chat_InputArea() 
		{
			ChannelArr=["Broadcast","Nearby","Guild","Party","Whisper","System","Notice","Horn"];
			channelTxt.addEventListener(MouseEvent.MOUSE_OVER,overHandler);
			channelTxt.addEventListener(MouseEvent.MOUSE_OUT,outHandler);
			NewInput_mc.addEventListener(Event.CHANGE,changeHandler);
			show();
		}
		
	    private function changeHandler(evt:Event):void
		{
			show();
		}
		
		private function overHandler(evt:MouseEvent):void
		{
			ExternalInterface.call("ASShowTips_PlainText",this );
		}
		
		private function outHandler(evt:MouseEvent):void
		{
			ExternalInterface.call("ASHideTips_PlainText",this );
		}
		
		public function setHtmlTips(id:int):void
		{
			updateDefault(id);
			tipsHtml=ChannelArr[id].toString();
			channelTxt.textField.text=tipsHtml.substr(0,1);
		}
		
		public function updateDefault(curChannel:int):void
		{
			if(curChannel==0)
			{
				defaultTxt.text="Costs 1000 Gold per message";
			}
			else
			{
				defaultTxt.text="Costs 1 World Horn per message";
			}
		}
		
		public function show(bl:Boolean=false):void
		{
			if(NewInput_mc.length>0)
			{
				defaultTxt.visible=false;
			}
			else
			{
				defaultTxt.visible=bl;
			}
			
		}
		
	}
	
}
