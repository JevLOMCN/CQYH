/********************************************************************
	Created:	2013/03/27
	Filename: 	StudentDetailData
	file ext:	as
	Author:		hemu@snda
	Purpose:	Mentorship System View StudentDetailData data packet
*********************************************************************/

package ActionScript3.Master{
	
	public class MasterInfoListItemData extends Object
	{
		public var Id:int;
		public var Name:String;
		public var Level:int;
		public var ProfessionId:int;
		public var Profession:String;
		public var CanCongratulate:Boolean;
		public var CongratulateType:String;
		public var bMaster:Boolean;
		public var congCount:int;
		public var exp:int;//Reward EXP
		public var gold:int;//Reward Gold
		public var MasterValue:int;//Master Points
		//Keep for now; can be used later to mark graduated apprentices
		public var nState:int;//0: Graduation reqs not met, 1: Graduation reqs met, 2: Graduation requested
		public var bLeaveMaster:Boolean;
		public var bSelfReward:Boolean; //Graduated apprentice who became a master
	}
}