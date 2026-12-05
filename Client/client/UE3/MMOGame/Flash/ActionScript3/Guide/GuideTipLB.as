//
// Beginner tutorial
//
package ActionScript3.Guide
{
	import flash.display.DisplayObject;
	import flash.external.ExternalInterface;
	import flash.events.Event;
	import flash.events.MouseEvent;
	import flash.events.KeyboardEvent;
	import flash.display.MovieClip;
	import flash.text.TextField;
	import flash.text.TextFieldAutoSize;
	import flash.utils.getDefinitionByName;

	import scaleform.clik.core.UIComponent;
	import scaleform.clik.constants.InvalidationType;
	import scaleform.clik.controls.Button;
	import scaleform.clik.controls.ScrollBar;
	import scaleform.clik.controls.ScrollingList;
	import scaleform.clik.controls.ListItemRenderer;
	import scaleform.clik.events.ButtonEvent;
	import scaleform.clik.events.ListEvent;
	import scaleform.clik.data.DataProvider;
	import scaleform.clik.data.TreeDataProvider;
	import scaleform.clik.utils.Padding;
	
	import ActionScript3.MyPanel;
	import ActionScript3.MyTipButton;

	public class GuideTipLB extends MyPanel
	{
		public var cur_guide_id:int = 0;
		
		override protected function configUI():void
		{
			super.configUI();
			trace(">>>>>>>>>>>>>>> GuideTipLB::configUI");
			var close_mc:MovieClip = getChildByName("close_mc") as MovieClip;
			close_mc.addEventListener(MouseEvent.CLICK, onBtClickClose);
			trace("<<<<<<<<<<<<<<< GuideTipLB::configUI");
		}
			
		public function onBtClickClose()
		{
			this.visible = false;
			ExternalInterface.call("ASCloseGuidePanel", cur_guide_id);
		}
	}
}


























