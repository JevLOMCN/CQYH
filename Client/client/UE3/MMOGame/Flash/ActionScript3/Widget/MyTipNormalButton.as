package ActionScript3.Widget
{
	
	import flash.display.MovieClip;
	import flash.events.Event;
	import flash.events.MouseEvent;
	

	import scaleform.clik.core.UIComponent;
	import scaleform.clik.controls.RadioButton;
	import scaleform.clik.controls.UILoader;

	import flash.external.ExternalInterface;
	import scaleform.clik.controls.Button;

	//Use direct addressing here; indirect addressing has weird issues
	public class MyTipNormalButton extends Button
	{
		
		public var tabCaption:String;
		
		override protected function configUI():void 
		{
			super.configUI();
			
			//Disable button tooltips for now
			this.addEventListener( MouseEvent.ROLL_OVER, ShowTips);
			this.addEventListener( MouseEvent.ROLL_OUT, HideTips);
			

		}
				
		function ShowTips(e:Event)
		{
			ExternalInterface.call("ASShowTips_Tab", this);			
		}
		
		function HideTips(e:Event)
		{
			ExternalInterface.call("ASHideTips_Tab", this);

			
		}
	}

}