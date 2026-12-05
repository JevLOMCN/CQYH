package UI_EquipEnhance.EquipEnhanceAS3{
	
	public class EquipSlotPropertyData extends Object
	{
		// Current level
		public var CurLevel:int;
		public var LevelDesc:String;
		public var ShotDesc:String;
		public var Quality:int;
		// Max level
		public var MaxLevel:int;
		// Icon file path
		public var IconPath:String;
		// Equipment slot name
		public var EquipSlotName:String;
		// 5 attribute names
		public var EquipEnhanceProperty0_0:String;
		public var EquipEnhanceProperty0_1:String;
		public var EquipEnhanceProperty0_2:String;
		public var EquipEnhanceProperty0_3:String;
		public var EquipEnhanceProperty0_4:String;
		// Attribute boost values at current level
		public var EquipEnhanceEffect_0_0:String;
		public var EquipEnhanceEffect_0_1:String;
		public var EquipEnhanceEffect_0_2:String;
		public var EquipEnhanceEffect_0_3:String;
		public var EquipEnhanceEffect_0_4:String;
		// Whether it can still be upgraded
		public var CanEnhance:Boolean;
		// Attribute boost values at next level
		public var EquipEnhanceProperty1_0:String;
		public var EquipEnhanceProperty1_1:String;
		public var EquipEnhanceProperty1_2:String;
		public var EquipEnhanceProperty1_3:String;
		public var EquipEnhanceProperty1_4:String;
		
		public var EquipEnhanceEffect_1_0:String;
		public var EquipEnhanceEffect_1_1:String;
		public var EquipEnhanceEffect_1_2:String;
		public var EquipEnhanceEffect_1_3:String;
		public var EquipEnhanceEffect_1_4:String;
		// Text description at max level
		public var EnhanceDesc:String;
		// Abyss Coins
		//public var MoneyCost_0:int;
		// Gold
		//public var MoneyCost_1:int;
		
		//public var MoneyType:int;
		public var MoneyCostHtml:String;
		
		public var MoneyDescText:String;
		public var NextEnhcLevelHint:String="";
		
		public var EnhcClass:int;

		public function EquipSlotPropertyData() {
			// constructor code
		}
		
		
		public function GetCurrentDescExt_0():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty0_0 != null && EquipEnhanceProperty0_0 != "" )
			{
				Ret = EquipEnhanceProperty0_0;
			}
			return Ret;
		}
		
		public function GetCurrentDescExt_1():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty0_1 != null && EquipEnhanceProperty0_1 != "" )
			{
				Ret = EquipEnhanceProperty0_1;
			}
			return Ret;
		}
		
		public function GetCurrentDescExt_2():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty0_2 != null && EquipEnhanceProperty0_2 != "" )
			{
				Ret = EquipEnhanceProperty0_2;
			}
			return Ret;
		}
		
		public function GetNextDescExt_0():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty1_0 != null && EquipEnhanceProperty1_0 != "" )
			{
				Ret = EquipEnhanceProperty1_0;
			}
			return Ret;
		}
		
		public function GetNextDescExt_1():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty1_1 != null && EquipEnhanceProperty1_1 != "" )
			{
				Ret = EquipEnhanceProperty1_1;
			}
			return Ret;
		}
		
		public function GetNextDescExt_2():String
		{
			var Ret:String = "";
			if( EquipEnhanceProperty1_2 != null && EquipEnhanceProperty1_2 != "" )
			{
				Ret = EquipEnhanceProperty1_2;
			}
			return Ret;
		}
		

	}
	
}
