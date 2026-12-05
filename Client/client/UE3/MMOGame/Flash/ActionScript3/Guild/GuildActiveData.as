package ActionScript3.Guild {
	import ActionScript3.TreeListData;
	
	public class GuildActiveData extends TreeListData {
		public var ID:int;
		public var active_name:String;
		public var active_timer:String;
		public var active_map:String;
		public var active_content:String;
		public var current:int;//Current status
		public var max:int;//Max completion state
		public var active_state:int;//Current event completion status
		public function GuildActiveData() {
			// constructor code
		}

	}
	
}
