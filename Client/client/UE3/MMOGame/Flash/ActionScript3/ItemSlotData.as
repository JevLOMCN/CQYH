
package ActionScript3 {
	

public class ItemSlotData extends Object
{
	//Used for name lookup, matching the slot instance name for easy retrieval
	public var slotName:String = "";
	
	public var quantity:Number = 1;
	public var iconIndex:Number = -1;
	public var itemtype:String = "";
	public var itemIndex:Number = -1;
	public var iconName:String = "";
	public var itemColor:Number = 0;
	
	public var slotType:Number = -1;
	public var containerID:Number = -1;
	public var slotID:Number = -1;
	
	public var equipID:Number = 0;
	
	public function ItemSlotData() {
		super();		
	}
	
};

}