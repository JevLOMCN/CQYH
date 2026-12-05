
package UI_GoldStore.AS {

	public class GoldStoreItemData extends Object
	{
		public var GoldStoreID:int = 0;
		public var GoldStoreID_High:int = 0; // ID number
		public var GoldStoreID_Low:int = 0;
		public var Coupon:int = 0;          //Points
		public var Count:int = 0;		//Quantity
		public var times:int = 0;		//Trade time or order time
		public var ExchangeType:int = 0;//Trade type: 1 = Buy, 2 = Sell
		public var ExchangeTypeStr:String = "";
		public var dealTime:int;		//Fill time
		public var orderTime:int;		//Order time
		public var orderState:int = 0;	//Order status
		public var CurCount:int = 0; //Filled quantity

	};
}