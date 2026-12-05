

//Seems like we cannot do it this way
import gfx.managers.FocusHandler

class ActionScript.MyFocusMgr extends FocusHandler 
{
	private static var _instance:MyFocusMgr = instance;
	
	//Singleton class, obtained via static getter; call FocusHandler.instance statically.	
	public static function get instance():MyFocusMgr {
		if (_instance == null) { _instance = new MyFocusMgr(); }
		return _instance;
	}
	
	
	
	

}