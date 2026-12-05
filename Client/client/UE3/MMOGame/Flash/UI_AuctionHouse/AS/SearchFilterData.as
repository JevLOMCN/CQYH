package UI_AuctionHouse.AS {
	
	public class SearchFilterData 
	{

		// Item name
		public var item_name:String = "";		
		
		// Class
		public var player_class_idx:int = 0;
		public var player_class_list:Array = new Array();
		
		// Level
		public var lv_min:int = 0;
		public var lv_max:int = 100;
		
		// Quality
		public var item_color_idx:int;
		public var item_color_list:Array = new Array();
		
		// Status
		public var auction_status:int;
		public var auction_status_list:Array = new Array();
	}
	
}
