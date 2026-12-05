package ActionScript3
{
	public class TreeListData extends Object
	{
		public static const C_Type_Leaf = 0;
		public static const C_Type_Branch_Closed = 1;
		public static const C_Type_Branch_Opened = 2;
		
		public var label:String;
		public var index:int; // Index in the array
		public var type:int; // Expanded state
		public var deepth:int; // Hierarchy depth
		public var visible:Boolean;
		
		public function toString():String 
		{
            return "[TreeListData " + index + ", " + label + ", " + type + ", " + deepth + ", " + visible +"]";
        }
	}
}