
package UI_AuctionHouse.AS {
	import ActionScript3.Slot.ItemSlotData;

	
	public class SellInfoData extends Object
	{
		public var ItemData:ItemSlotData;// = new ItemSlotData();
		//public var ContainerID:int = -1;
		//public var SlotID:int = -1;
		public var ItemName:String = "";	
		
		public var AuctionTime:int;	// Auction duration	
		
		public var ActionTotalPrice:int; // Total bid price
		public var ActionUnitPrice:int; // Unit bid price		
		public var TotalFixedPrice:int; // Total buyout price
		public var ManagePrice:int; // Listing fee
		public var DefaultPrice:int; // Default price
		
		public var ManageInfo:String = ""; // Listing fee notice
		public var TaxInfo:String = ""; // Tax notice
		
		//public var CurrentPlayerMoney:int; // Player current gold
		
		public var ShowUnitPrice:Boolean; // Show unit price
	};
}