package ActionScript3.Option.AdvancedVideo
{
	public class OptionItemData
	{
		//Field settingName
		public var optionKey:String;
		//Data type
		public var type:int;
		//Display name
		public var title:String;

/*
Slider may need to show MinValue and MaxValue; min drag step byDetalStep (0 = smooth slide with no step limit)
Both int and float use the sliderValue field
*/
		public var sliderValue:Number;
		public var MaxValue:Number;
		public var MinValue:Number;
		public var byDetalStep:Number;
		
		//ComboBox-style dropdown list
		public var ddmListData:Array;
		//Selected index
		public var ddmSelectedIndex:int;
		
		//Boolean data
		public var checkButtonSelected:Boolean;
	}
}