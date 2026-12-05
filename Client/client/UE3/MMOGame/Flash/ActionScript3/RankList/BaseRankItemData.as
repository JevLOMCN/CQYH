package ActionScript3.RankList {
	
	public class BaseRankItemData {

		public var Id:int;//Character ID
		public var RankIndex:String;// Character rank
		public var OnLine:Boolean;//Whether online
		public var RoleName:String;//Character name
		public var Job:String;//Character class
		public var GuildName:String;//Guild name
		public var Level:String;//Player level
		public var Ranking:int; // 0: No change, 1: Down, 2: Up (rank change)
		public var IsPlayer:Boolean=false;//Whether self

	}
	
}
