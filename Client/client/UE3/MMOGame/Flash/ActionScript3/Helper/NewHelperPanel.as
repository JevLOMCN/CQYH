package ActionScript3.Helper
{
	import ActionScript3.MyPanel;
	import flash.external.ExternalInterface;
	import flash.text.TextField;
	import ActionScript3.Common.CustomScrollBar;

	public class NewHelperPanel extends MyPanel
	{
		public var helper_desc_tf:TextField;
		public var scrollbar:CustomScrollBar;

		override protected function configUI():void
		{
			this.ShowMode="BC";
			super.configUI();
/*			var helper_data:Object = new Object();
			helper_data.helper_title = "Hahaha"
			helper_data.helper_desc = "Lorem ipsum long placeholder test text..."
			UCUpdateHelperDetail(helper_data);*/
		}

		public function UCUpdateHelperDetail(detail_data:Object):void
		{
			if (detail_data)
			{
				this.SetWindowTitle(detail_data.helper_title);
				this.helper_desc_tf.htmlText = detail_data.helper_desc;
				//trace(detail_data.helper_desc,this.helper_desc_tf.getTextFormat().size);
			}
			else
			{
				this.SetWindowTitle("");
				this.helper_desc_tf.text = "";
			}
		}

		
		public function UCSetWindowTitle(title:String):void
		{
			SetWindowTitle(title);
		}
	}
}