/********************************************************************
Created:2013/04/17
Filename: ItemTipData
file ext:as
Author:hemu@snda
Purpose: Tips System View ItemTipData data packet
*********************************************************************/

package ActionScript3.Tips
{

	public class ItemTipData extends Object
	{
		public var Id:int;
		public var IsEquip:Boolean;
		public var ItemName:String;
		public var IconName:String;
		public var PartName:String; 		//Equipment type Wired
		public var ItemLevel:String;
		public var RequireLevel:String;
		public var IsEquiped:Boolean;
		public var RepairState:String;
		public var ColorName:String;
		public var Profession:String; 
		public var Power:String;
		public var Bind:String;
		public var Gender:String;
		public var IsCompare:Boolean;
		
		public var MainParameter:String;
		public var RandomParameter:String; 			//Random attributes
		public var EnhanceParameter:String; 		//Enhancement attributes
		public var LuckyParameter:String; 			//Luck attribute
		public var AddParameter:String;
		public var WeightParameter:String;//Weight attribute
		public var PurityParameter:String="";//Purity (ore-specific)
		public var ShowSkill:Boolean;
		//public var SkillSlotCnt:String;				// Inscription
		public var SkillDesc:Array=[];	//Inscription description
		public var SkillIconName:Array=[];//Inscription image
		public var SkillName:Array=[];//Inscription name
		public var ShowSoul:Boolean;
		public var SoulIconName:Array;				//Spirit infusion data
		public var SoulIconType:Array;
		public var SoulName:Array;
		public var bShowSuit:Boolean;
		public var SuitParameter:String;			//Set
		public var WeatherParameter:String;         //Weather
		public var SignParameter:String;			//Signature
		public var ReputationText:String;			//Info when selling in shop
		public var bUnIdentified:Boolean;

		public var Duration:String;
		//public var Price:String;
		public var ExpireTime:String;
		public var Damage:int;
		public var Life:int;
		public var Money:String;
		public var ForbidTrade:String;
		public var ForbidSell:String;
		public var ForbidDecompose:String;
		public var bShowItemEffect:Boolean;
		
		public var unIdentifiedText:String;
		
		public var LevelUpPoint:String="";//Upgrade points
		public var IsGotten:String="";//Whether this skill is learned
	}

}