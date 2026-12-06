///////////////////////////////////////////////////////
// 描述：Launcher提供的功能
//
// 版本：v3.0
// 时间：2024-07
//
///////////////////////////////////////////////////////


//启动器通用配置Begin=====================================================================================================================================================================
var LauncherConfigInfo = {
	"preLauncherId": "29",
	"preLauncherGameId": "791001113",
	"preBranchId": "8856",

	"gameLauncherId": "29",
	"gameAppId": "991002359",
	"gameBranchId": "8857",

	"getGameVer2DatUrl": function(appId, branchId) {
		return "/build/ver2data/" + appId + "/" + branchId + "/-1/ver2.dat";
	}
}
LauncherConfigInfo.preCdnBaseUrl = "http://127.0.0.1/v3launcher"
LauncherConfigInfo.preLauncherUpdateCode = "zone" + LauncherConfigInfo.preLauncherGameId + "_" + LauncherConfigInfo.preBranchId + "_v3"

LauncherConfigInfo.cdnBaseUrl = "http://127.0.0.1/v3launcher"
LauncherConfigInfo.gameCdnBaseUrl = "http://127.0.0.1/v3client"
LauncherConfigInfo.gameVer2DatUrl = LauncherConfigInfo.getGameVer2DatUrl(LauncherConfigInfo.gameAppId, LauncherConfigInfo.gameBranchId);


//启动器通用配置End=====================================================================================================================================================================


//C++回调方法Begin=====================================================================================================================================================================

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用时机：launcher启动时，会调用此接口设置当前游戏的ID，告诉JS当前启动游戏的ID；
//gameID是游戏的标示符，一般为英文，如wz，duobao；
//应该是设置LauncherMain对象的m_curGame变量，但m_curGame也可在LauncherMain对象中直接硬编码，因为不同游戏会使用不同的LauncherMain.js
//launcher 2.0.1以及以上版本支持的回调接口
function SetCurrentGame(gameid)
{
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用时机：launcher启动时，调用此接口清空已经安装的游戏，之后会通过AddGame刷新当前安装的游戏；
//launcher 2.0.1以及以上版本支持的回调接口
//好像C++没有调
function ClearGameList()
{
  
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//进度回调函数，下载时的进度直接回调这个接口，同时设置信息也可以通过回调此接口，只要传入progress参数为-1就行，
//这是个遗留问题，现在已经增加了SetInfo接口用来设置信息，c++代码中设置信息时会首先回调SetInfo，若发现未定义SetInfo，
//才会调用SetProgress来设置信息
//回调时机：补丁下载过程中，调用此接口不断刷新下载进度；设置信息时，发现未定义SetInfo，会继续调用此接口来设置信息
//launcher 2.0.1以及以上版本支持的回调接口
//特别注意，launcher 2.0.1只支持此接口来设置Message，不支持SetInfo回调接口来设置Message
function SetProgress(gameid, progress, taskName)
{
	progress = progress.toFixed(2)
    LauncherUserCustomFn.SetProgress(gameid, progress, taskName)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：当要设置界面显示的信息时，调用此接口
//launcher 2.0.2以及以上版本支持的回调接口
function SetInfo(gameid, strInfo)
{		
	LauncherUserCustomFn.SetInfo(gameid, strInfo);
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：在执行补丁时，调用此接口告知补丁执行的进度，若此接口未定义，会进而调用SetProgress接口完成进度设置
//launcher 2.0.2以及以上版本支持的回调接口
function SetExePatchProgress(gameid, nCurProgress)
{
	if(0 > nCurProgress)
	{
		nCurProgress = 0;
	}
	nCurProgress = nCurProgress.toFixed(2)
	LauncherUserCustomFn.SetProgress(gameid, nCurProgress, "");
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：前置更新和分区更新，启动时，或者执行完一个补丁完毕时，会调用此接口更新本地版本号
//launcher 2.0.1以及以上版本支持的回调接口
function SetVersion(gameid, strCurLocalVer)
{
	LauncherMain.SetVersion();
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//设置前置更新完成之后所进行的动作；
//launcher 2.0.6以及以上版本支持的回调接口
function CPlusCall_StartUpdate(gameid, strUpdateID)
{
	
	
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：前置更新，或者分区更新，启动时，c++会回调此接口来通知JS当前服务器的最新版本；
//对于当前服务器的最新版本有显示或者其他需求的，可以实现此函数；
//launcher 2.0.2以及以上版本支持的回调接口
function SetFinallyVersion(gameid, strServerLatestVer)
{
	
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用此接口让启动游戏不可用
//回调时机：当有前置更新，在更新启动时，调用此接口,让启动游戏按钮不可用；
///////////前置更新完毕，点击启动游戏后，若有分区更新，更新启动时，也要调用此接口，让启动游戏不可再点击；
//launcher 2.0.1以及以上版本支持的回调接口
function DisableStart(gameid)
{
    LauncherUserCustomFn.DisableStart(gameid);
    
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用此接口让启动游戏可用，
//回调时机：前置更新完毕时，以及分区更新完毕时，EnableStart根据当前更新的状态来做相应的逻辑处理；
//launcher 2.0.1以及以上版本支持的回调接口
function EnableStart(gameid)
{
	if (LauncherAPI.updating) {
		LauncherAPI.updating = false
	}
    LauncherUserCustomFn.EnableStart(gameid)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用此接口更新下载速度，
//回调时机：当速度发生变化时
//launcher 2.0.7以及以上版本支持的回调接口
function UpdateDownloadSpeed(gameid,strDownloadSpeed) 
{
    LauncherUserCustomFn.UpdateDownloadSpeed(gameid, strDownloadSpeed)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用此接口更新剩余下载时间
//回调时机：速度变化，已加载数据变化时更新
//launcher 2.0.17以及以上版本支持的回调接口
function UpdateDownloadRemainingTime(gameid, strDownloadRemainingTime) 
{
    LauncherUserCustomFn.UpdateDownloadRemainingTime(gameid, strDownloadRemainingTime)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//调用此接口更新已下载数据以及总大小
//回调时机：下载数据变化时
//launcher 2.0.7以及以上版本支持的回调接口
function UpdateDownloadedSize(gameid, strDownloadedSize)
{
	LauncherUserCustomFn.UpdateDownloadedSize(gameid, strDownloadedSize)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：程序关闭时调用此接口，如果程序退出要做一些定制化的操作，请在此接口中实现；
//launcher 2.0.2以及以上版本支持的回调接口
function OnClose()
{
	
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：当JS代码中，调用了c++提供的接口“DoPing”，c++做完这个动作之后，会回调PingResult来告知结果
//nIPID是ping的那个IP的标示符，nResponseTime是IP返回的时间，单位是毫秒；
//DoPing接口中有详细介绍传入参数的Json格式
//传给DoPing的Json格式如这样：[{"id":"1", "ip":"192.168.0.1"},{"id":"2", "ip":"192.168.0.2"}]
//有DoPing需求的请实现此回调接口
//launcher 2.0.1以及以上版本支持的回调接口
function PingResult(nIPID, nResponseTime)
{
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：当更新出现错误时，不包括下载错误，下载错误调用OnDownloadErrorInfo
//nErrorID是当前错误ID，有此需求的，可以根据当前错误ID来进行一些处理，
//此条回调一般不需关心，因为Launcher会弹出一些提示框来告诉用户，也会记录日志，有强烈需求的，可以看看出错ID的含义；
//目前错误ID意义如下：
//101:选区失败 请检查ver2.dat中是否有选的这个区
//102:判断出需要更新 但是不存在这样的一条补丁路径
//103:打开本地的filelist.dat文件失败
//104:获取远程的fileList.dat内容失败
//105:GetFileListForPackage调用 eFilePosType参数错误 只能是FILE_FROM_LOCAL或者FILE_FROM_URL这两个标识
//106:fileList.dat解析失败 导致package对象只有部分初始化！
//107:ver2.dat的区信息配置得有问题 不能让must>max 区版本信息配置错误！ must不允许大于max！
//108:getNoUpgradePackges之后 处理某个补丁的filelist.dat出错
//109:getPath 处理某个补丁的filelist.dat出错
//110:getPath出错
//111:远程的fileList.dat内容MD5校验失败
//301:获取文件MD5值出错
//302:客户端文件损坏，建议关闭程序后重新打开,本地文件MD5和服务器上文件的MD5不匹配；
//305:运行程序出错，补丁中有需要立即启动的程序时，启动失败；
//307:删除文件失败，补丁中有需要删除的文件时，删除出错；
//308:Spkpatch.dll加载失败，此条错误是零世界项目组专用的，
//309:Spkpatch.dll函数加载不成功，此条错误是零世界项目组专用的，
//310:执行完了差异更新函数PatchPkg 并返回失败  导致差异更新失败，此条错误是零世界项目组专用的，
//311:不支持的更新类型，目前只支持PList类型的更新方式；
//400:下载失败
//500:您的磁盘空间不足，请确认有足够的空间存放补丁文件
//600:补丁执行错误，2.0.4以上版本支持；
//launcher 2.0.2以及以上版本支持的回调接口
function OnError(gameid, nErrorId)
{
	LauncherUserCustomFn.OnError(gameid, nErrorId)
}

//LauncherDlg会通过调用IE的JavaScript Excute接口来回调此接口
//回调时机：当下载出现错误时，回调此接口告知下载出错的具体信息；
//launcher 2.0.2以及以上版本支持的回调接口
function OnDownloadErrorInfo(gameid, strDownloadErrInfo)
{
}

function GetDocName()
{
	return "LauncherUserCustomFn";	
}

function GetOriginCoordinate()
{
}

function ShowHideG_Set(flag)
{
	
}

function RepairSingleProgress(progress) {
	progress = progress.toFixed(2)
	LauncherUserCustomFn.RepairSingleProgress(progress)
}

function RepairTotalProgress(progress, isDownload) {
	progress = progress.toFixed(2)
	LauncherUserCustomFn.RepairTotalProgress(progress, isDownload)
}

function RepairCurFileName(curFileName) {
	LauncherUserCustomFn.RepairCurFileName(curFileName)
}

function CancelRepairClientResult() {
	LauncherUserCustomFn.CancelRepairClientResult()
}

function NeedRepairClient() {
	LauncherUserCustomFn.NeedRepairClient()
}

// 开始下载类型：showDownload：正常更新下载；backDownload后台预下载
function StartDownloadType(gameId, type) {
	LauncherUserCustomFn.StartDownloadType(gameId, type)
}

// 打开设置
function OpenSetting(launcherId) {
	LauncherUserCustomFn.OpenSetting()
}

// 打开强制退出提示页面
function OpenForceExitPage() {
	if (LauncherSDK.hasForceExitPage) {
		return LauncherUserCustomFn.OpenForceExitPage()
	} else {
		LauncherSDK.SetTrayMode(0)
		LauncherSDK.Close()
	}
	return 0;
}

/**
 * 1 全文件磁盘满弹框提示/用户点击取消
 * 2 更新磁盘满错误提示
 * @param {*} bizCode 
 */
function OnBusinessCodeHandle(bizCode) {
	LauncherUserCustomFn.OnBusinessCodeHandle(bizCode)
}

// 核心区域，不会镂空
// 参数 x轴开始点，x轴结束点，y轴开始点，y轴结束点;  返回空字符串不开启此功能
function getCoreAreaXY() {
	//return "";
	try {
		var data = LauncherUserCustomFn.getCoreAreaXY()
		if (!data) {
			data = ""
		}
	} catch(e) {
		data = ""
	}

	return data
}

/**
 * 账号切换成功回调
 * @param {*} bizCode 
 */
 function OnSwitchAccountCallback() {
	LauncherUserCustomFn.OnSwitchAccountCallback()
}

//C++回调方法End=====================================================================================================================================================================








//C++SDK Begin=====================================================================================================================================================================


/**
 * Launcher提供的 SDK
 */
 var LauncherSDK = {
	// 是否有强制退出页面
	"hasForceExitPage": false,
	// 是否使用扩展接口的控制信号
	"external_ready": false,
	"launcherId": "-1",
	"branchId": "-1",
    "launcherUpdateCode": "-1",
    // launcher自更新标识
    "launcherUpdating": false,
    // 游戏更新标识
    "gameUpdatingMap": {},
    "dpiScale": 1,
	// 是否开启选区功能
	"areaEnable": true,
	// 是否开启分区更新功能
	"areaUpdateEnable": false,
	// 是否支持登录
	"loginEnable": false,
	"cookieFilePath": "LauncherSkin3.0\\cookie\\",
	// 是否有强制显示开始游戏按钮
	"forceStartGameEnable": true,
    // 初始化
    "Init": function () {
		// 启动扩展调用
		LauncherSDK.external_ready = true;
		// try {
		// 	var userAgent = navigator.userAgent;
		// 	if (userAgent.indexOf("Chrome")!== -1 && userAgent.indexOf("Safari") !== -1 && userAgent.indexOf("Edg") === -1) {
		// 		LauncherSDK.external_ready = false;
		// 		//alert("关闭SDK:" + LauncherSDK.external_ready)
		// 	}
		// } catch(e) {
			
		// }
		LauncherSDK.launcherId = LauncherConfigInfo.gameLauncherId
        if (LauncherSDK.external_ready) {
            window.external.onSkinLoaded();
        }

        // 禁止窗口内容选中
        document.body.onselectstart = function () {
            return false;
        };

		window.onerror = function () { return true; };

    },
	"ClearCookies": function (path, keyParts) {
		var hasClearFlag = LauncherSDK.ReadFromFile(LauncherConfigInfo.preLauncherGameId, path, "utf8")
		if (hasClearFlag && hasClearFlag == "1") {
			LauncherSDK.DeleteCookiesByKeyParts(keyParts)
			LauncherSDK.WriteToFile(LauncherConfigInfo.preLauncherGameId, path, "0", "utf8")
		}
	},
	/**
	 * 根据多个 Key 片段模糊删除 Cookie（IE7 兼容）
	 * @param {array} keyParts - 要匹配的 Key 片段数组，如 ["user", "temp"]
	 */
	"DeleteCookiesByKeyParts": function (keyParts) {
		// 1. 获取所有 Cookie 并分割成数组
		var cookies = document.cookie.split(';');
	
		// 2. 遍历所有 Cookie（IE7 需用传统 for 循环）
		for (var i = 0; i < cookies.length; i++) {
			var cookie = cookies[i];
			// 3. 兼容处理：移除首尾空格并分割 Key
			var parts = cookie.split('=');
			var key = parts[0].replace(/^\s+|\s+$/g, ''); // 替代 trim()
		
			// 4. 检查是否匹配任意一个 Key 片段
			for (var j = 0; j < keyParts.length; j++) {
				if (key.indexOf(keyParts[j]) !== -1) {
					LauncherSDK.DelCookie(key)
					break; // 匹配到任意一个片段即可删除
				}
			}
		}
	},
	"SetCookie":function(name, value, days) {
		var exp  = new Date();
		if (!days) {
			days = 30
		}
		exp.setTime(exp.getTime() + days*24*60*60*1000);
		document.cookie = name + "="+ encodeURIComponent(value) + ";path=/;expires=" + exp.toGMTString();
	},
	"GetCookie":function(name) {
		var arr = document.cookie.match(new RegExp("(^| )"+name+"=([^;]*)(;|$)"));
		if(arr != null) 
		{
			try {
				return decodeURIComponent(arr[2]); 
			} catch (e) {

			}
		}
		return null;
	},
	"DelCookie": function(name) {
		document.cookie = name + "=;expires=Thu, 01 Jan 1970 00:00:00 GMT;path=/";
		document.cookie = name + "=;expires=Thu, 01 Jan 1970 00:00:00 GMT;";
	},
	"SetFileCookie":function(name, value, days) {
		var filePath = LauncherSDK.cookieFilePath + name + ".cookie";
		LauncherSDK.WriteToFile(LauncherConfigInfo.preLauncherGameId, filePath, value, "utf8", false)
	},
	"GetFileCookie":function(name) {
		try {
			var filePath = LauncherSDK.cookieFilePath + name + ".cookie";
			return LauncherSDK.ReadFromFile(LauncherConfigInfo.preLauncherGameId, filePath, "utf8")
		}catch (e) {
			
		}
		return null;
	},
	"DelFileCookie": function(name) {
		var filePath = LauncherSDK.cookieFilePath + name + ".cookie";
		LauncherSDK.WriteToFile(LauncherConfigInfo.preLauncherGameId, filePath, "", "utf8", false)
	},
    "CopyFile": function(originFilePath, targetFilePath) {
        if( LauncherSDK.external_ready) {
            var result = window.external.CopyFile(originFilePath, targetFilePath);
            return result
        }
    },
    // 以下可以使用的扩展接口的包装，用于调用外部接口
	//
	// 更新窗口，包括形状、背景等，在窗口形状、背景、半透明内容发生变化时调用
    "UpdateWindow": function () {
		if(LauncherSDK.external_ready) {
			window.external.UpdateWindow();
		}
    },
	
	// 窗口开始拖动，如果设定了某个位置，可以用鼠标拖动窗口，则应在鼠标左键按下时，调用此接口
    "MoveWindow": function () {
		if( LauncherSDK.external_ready)
			return window.external.MoveWindow();
    },
	// 最小化窗口，调用此接口可使窗口最小化
    "Minimize": function () {
		if( LauncherSDK.external_ready)
			return window.external.MinimizeLauncher();
    },
	// 关闭窗口，调用此接口可以关闭窗口，这将引起程序退出
    "Close": function () {
		if( LauncherSDK.external_ready)
			return window.external.CloseLauncher();
    },
	
	// 开始游戏，在需要启动游戏时调用，调用后将直接启动游戏程序，（游戏程序的路径在配置文件中配置）
	// 参数：gameidName, 游戏的ID名称，需和配置文件中配置一致。比如"SuddenAttack"
	//       param，游戏的启动参数，即游戏启动命令行中的参数，如“-192.168.20.2:6053 -start”
    "StartGame": function (gameidName, param) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.StartGame(gameidName, param)
			return ret;
		}
    },
	// 启动分区更新，一般在游戏真正启动前调用
	// 参数：areaNo，区号
	//		 upname，更新内容名称，需和配置中一致，如“SuddenAttackZone“
	// 返回：0, 目前无需更新
	//		 1，更新已启动
	"StartUpdate": function (gameidName, areaNo, upname) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.StartUpdate(gameidName, areaNo, upname);
			return ret;
		}
        return 0
	},
	"StopUpdate": function(gameidName) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.StopUpdate(gameidName)
			LauncherSDK.gameUpdatingMap[gameidName] = false
			return ret;
		}
		return 0;
	},
	// 运行一个exe文件，一般在程序需要启动外部辅助程序时调用，如启动系统配置程序等
	// 参数：exePath,启动文件的路径，以Launcher目录为原点的相对路径
	//		 param，程序的启动参数
	//		 flag, 0：启动后立即返回；1：启动后等待结束后返回
	"RunExe": function(exePath, param, flag) {
		if( LauncherSDK.external_ready)
			return window.external.RunExe(exePath, param, flag);
	},
	"GetLocalCurVer": function (gameidName, strUpdateName) {
		if( LauncherSDK.external_ready ) {
			return window.external.GetLocalCurVer(gameidName, strUpdateName, "0");
		} else {
			return "0.0.0.0"
		}
	},
	"GetNewLocalCurVer": function (gameidName, strUpdateName) {
		if( LauncherSDK.external_ready ) {
			return window.external.GetNewLocalCurVer(gameidName, strUpdateName, "0");
		} else {
			return "0.0.0.0"
		}
	},
	"GetLocalCurVerView": function (gameidName, strUpdateName) {
		if( LauncherSDK.external_ready ) {
			return window.external.GetLocalCurVerView(gameidName, strUpdateName, "0");
		} else {
			return "0.0.0.0"
		}
	},
	"GetServerLatestVer": function (gameidName, strUpdateName, strAreaNo){
		if( LauncherSDK.external_ready)
			return window.external.GetServerLatestVer(gameidName, strUpdateName, strAreaNo);
	},
	// 读取文本文件内容
	// 参数：path, 文件所在路径，以Launcher目录为原点的相对路径
	//		 codePage，文件编码，如“utf8”
	// 返回：文件的所有内容字符串
	// 说明：请勿读取太大的文件
	"ReadFromFile": function (gameidName, path, codePage){
		if( LauncherSDK.external_ready ) {
			return window.external.ReadFromFile(gameidName, path, codePage);
		}
		return "";
    },
	// 写入文本文件内容
	// 参数：path, 文件所在路径，以Launcher目录为原点的相对路径
	//		 content, 文件内容，字符串格式
	//		 codePage，文件编码，如“utf8”
	//		 isAppend, 是否添加，如果为true，则新写内容在文件最后
	"WriteToFile": function (gameidName, path, content, codePage, isAppend) {
		if( LauncherSDK.external_ready)
			return window.external.WriteToFile(gameidName, path, content, codePage, isAppend);
    },
	// 读取网络文件内容（文本）
	// 参数：url, 网络内容所在的url
	//		 code_page,文件编码，如“utf8”
	//		 type，类型 1非鉴权，2鉴权
	// 返回：返回文件的所有内容
	// 说明：请勿读取太大的文件
	"GetURL": function(url, code_page, type) {
		if( LauncherSDK.external_ready) {
			type = type || 1
			return window.external.GetURL(url, code_page,type);
		}
		return null;
	},
	// 从网络下载文件
	// 参数：url, 网络内容所在的url
	//		 file，保存为本地的文件路径
	// 返回：返回下载文件的大小
	// 说明：1，可以适用于任意类型内容
	//		 2，同步下载，直到下载完成才返回，下载太大的文件可能有很长时间无法做用户响应	
	"DownloadToFile": function(url, file) {
		if( LauncherSDK.external_ready) {
			try {
				return window.external.DownloadToFile(url, file);
			} catch (e) {
			}
		}
		return ""
	},
	// 启用Pint功能
	// 参数：pingliststr，目标地址列表，格式如下
	//			[{"id":"1", "ip":"192.168.0.1"},{"id":"2", "ip":"192.168.0.2"}]
	//			说明 id：自定，返回结果时的标识；ip:目标地址
	//		 ping_count：Ping的次数
	// 说明：异步调用，调用后立即返回，Pint的结果通过回调返回	
	"DoPing": function(pingliststr, ping_count) {
		if( LauncherSDK.external_ready)
			return window.external.DoPing(pingliststr, count);
	}, 
	// 跨框架Js调用
	// 参数：docName，目标框架的doc名称（每个DOC通过JS调用接口返回自己的名称）
	//		 func，JS函数名
	//		 paramlist，参数列表，每个参数以‘,’分隔,参数中含有‘,’以‘\’进行转义,‘\’使用‘\\’表示
	//				如：param1,param2, p\,pp, p\\ppp...
	"AcrossFrameCallJsFunc":function (docName, func, paramlist) {
		if( LauncherSDK.external_ready)
			return window.external.AcrossFrameCallJsFunc(docName, func, paramlist);
	},
	// 读去INI文件中指定项的内容
	// 参数：file，ini文件的路径，以Launcher所在目录为原点的相对路径
	//		 section，ini文件中的分组
	//		 key，ini文件中的key
	// 返回：返回INI文件中该项的内容
	"ReadIniValue":function (gameidName, file, section, key) {	
		if( LauncherSDK.external_ready)
			return window.external.ReadIniValue(gameidName, file, section, key);
	},	
	// 域名解析ip
	"NameToIp":function (name) {	
		if( LauncherSDK.external_ready)
			return window.external.NameToIp(name);
	},	
	// 获取mac地址
	"GetMac":function () {	
		if( LauncherSDK.external_ready)
			return window.external.GetMac();
	},	
	// 对网页中，所有某个class样式的元素，启用鼠标拖动窗口
	// 参数：cls，样式名
	"mousedown":false,
    "EnableMove": function (cls) {
        function hasNoMove(el) {
            var node = el;
            var re = /\bno_move\b/;
            if (node.className && re.test(node.className)) return true;
			node = node.parentNode;
			if (node.className && re.test(node.className)) return true;
            return false;
        }
        var $el = $("." + cls);
        $el.on("mousedown", function (e) {
            if (hasNoMove(e.target)) return;
            LauncherSDK.mousedown = true;
        });
        $el.on("mousemove", function (e) {
            if (LauncherSDK.mousedown) {
                LauncherSDK.mousedown = false;
                LauncherSDK.mouseup = true;
                LauncherSDK.MoveWindow();
            }
        });
        $el.on("dragstart", function (e) {
            if (hasNoMove(e.target)) return;
            LauncherSDK.mousedown = true;
            return false;
        });
    },
    "getElementsByClassName": function (eleClassName) {
        var getEleClass = []; //定义一个数组
        var myclass = new RegExp("\\b" + eleClassName + "\\b"); //创建一个正则表达式对像
        var elem = document.getElementsByTagName("*"); //获取文档里所有的元素
        for (var h = 0; h < elem.length; h++)
        {
            var classes = elem[h].className; //获取class对像
            if (myclass.test(classes)) getEleClass.push(elem[h]); //正则比较，取到想要的CLASS对像
        }
        return getEleClass; //返回数组
    },
	// 切换配置
	// GameSaveDir: 游戏目录路径。例如：.\\wushuang
	// DestGameName: 游戏GameIDName。例如：100000600
	"ChangeToAnotherGameConfig": function (gameidName, GameSaveDir, appId, branchId) {
		if (LauncherSDK.external_ready) {
            var token = APIHandle.token
			return window.external.ChangeToAnotherGameConfig(gameidName, GameSaveDir, LauncherSDK.launcherId, appId, branchId, token);
		}
        return true
	},
	"IsFileExist": function(path) {
		if( LauncherSDK.external_ready) {
			return window.external.IsFileExist(path);
		}
	},
	"GetToken": function() {
		if( LauncherSDK.external_ready)
			return window.external.GetToken();
	},
	"QuitLogin": function() {
		if( LauncherSDK.external_ready)
			return window.external.QuitLogin();
	},
	"RepairClient": function(gameidName, repairDirPath, strUpdateName) {
		if( LauncherSDK.external_ready)
			return window.external.RepairClient(gameidName, repairDirPath, strUpdateName);
	},
	"CancelRepairClient": function(gameidName, strUpdateName) {
		if( LauncherSDK.external_ready)
			return window.external.CancelRepairClient(gameidName, strUpdateName);
	},
	"StartBackDownload": function(gameidName, areaNo, upname) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.StartBackDownload(gameidName, areaNo, upname);
			return ret;
		}
        return 0
	},
	// 单位KB
	"SetLimitSpeed": function(speed) {
		if (speed < 0) {
			speed = 0
		}
		if( LauncherSDK.external_ready) {
			speed = speed * 1000
			// C++接口默认为 字节
			var ret = window.external.SetLimitSpeed(speed);
			return ret;
		}
	},
	// trayMode:1 托盘， trayMode:0 直接关闭
	"SetTrayMode": function(trayMode) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.SetTrayMode(trayMode);
			return ret;
		}
	},
	"LoginGame": function(gameId, appInfo, gamePath, areaId, groupId) {
		if( LauncherSDK.external_ready) {
			if (!areaId) {
				areaId = -1
			}
			if (!groupId) {
				groupId = -1
			}
			var ret = window.external.LoginGame(gameId, appInfo, gamePath, areaId, groupId);
			return ret;
		}
        return 0
	},
	"GetInstallDir": function(gameId) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.GetInstallDir(gameId);
			return ret;
		}
        return ""
	},
	"OpenFolder": function(path) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.OpenFolder(path);
			return ret;
		}
        return 0
	},
	"OpenURL": function(url) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.OpenURL(url);
			return ret;
		}
        return 0
	},
	"GetAuthInfo": function(gameId, url) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.GetAuthInfo(gameId, url);
			return ret;
		}
        return ""
	},
	"UpdateAuthCode": function(httpCode) {
		if( LauncherSDK.external_ready) {
			window.external.UpdateAuthCode(httpCode);
		}
	},
	/**
	 * 用户信息
	 * @returns string类型 {"username": "138****0001"} 
	 */
	"GetUserInfo": function() {
		if( LauncherSDK.external_ready && LauncherSDK.loginEnable) {
			var ret = window.external.GetUserInfo();
			return ret;
		}
        return "{}"
	},
	"GetTicketForAppid": function(appId) {
		if( LauncherSDK.external_ready && LauncherSDK.loginEnable) {
			var ret = window.external.GetTicketForAppid(appId);
			return ret;
		}
        return ""
	},
	/**
	 * 检查影响Launcher运行的程序，如果存在则退出启动器，如果不存在则继续后续操作
	 * @returns 
	 */
	"CheckRelatedAppExistStatus": function(){
		if( LauncherSDK.external_ready) {
			var ret = window.external.CheckRelatedAppExistStatus();
			return ret;
		}
		return false
	},
	/**
	 * 设置本地版本
	 * @param {*} gameId 
	 * @param {*} upname 
	 * @param {*} version 
	 * @param {*} viewVersion 
	 * @returns 
	 */
	"SetLocalVersion": function(gameId, upname, version, viewVersion) {
		if( LauncherSDK.external_ready) {
			var ret = window.external.SetLocalVersion(gameId, upname, version, viewVersion);
			return ret;
		}
		return 0
	},
	/**
	 * 比较版本
	 * @param {*} v1 
	 * @param {*} v2 
	 * @returns 
	 * 1：v1 > v2
	 * -1：v1 < v2
	 * 0：v1 == v2
	 */
	"CompareVersions": function(v1, v2) {
		// 兼容 IE7-IE11 的字符串分割方法（手动实现 split）
		function splitString(str, delimiter) {
			var result = [];
			var current = '';
			var strLen = str.length;
			
			// 如果字符串为空，返回包含空字符串的数组
			if (strLen === 0) {
				result[0] = '';
				return result;
			}
			
			for (var i = 0; i < strLen; i++) {
				if (str.charAt(i) === delimiter) {
					result[result.length] = current;
					current = '';
				} else {
					current += str.charAt(i);
				}
			}
			// 添加最后一部分
			result[result.length] = current;
			return result;
		}
		
		// 处理空字符串或非字符串输入
		if (!v1) v1 = '0';
		if (!v2) v2 = '0';
		v1 = String(v1);
		v2 = String(v2);
		
		// 分割版本号
		var parts1 = splitString(v1, '.');
		var parts2 = splitString(v2, '.');
		
		// 确保两部分长度一致（不足补0）- 兼容 IE7-IE11（不使用 unshift）
		var len1 = parts1.length;
		var len2 = parts2.length;
		var maxLen = len1 > len2 ? len1 : len2;
		
		// 创建新数组，前面补0（使用数组索引赋值代替 unshift）
		var newParts1 = [];
		var newParts2 = [];
		var diff1 = maxLen - len1;
		var diff2 = maxLen - len2;
		
		// 为 parts1 前面补0
		for (var k = 0; k < diff1; k++) {
			newParts1[k] = '0';
		}
		for (var m = 0; m < len1; m++) {
			newParts1[diff1 + m] = parts1[m] || '0';
		}
		
		// 为 parts2 前面补0
		for (var n = 0; n < diff2; n++) {
			newParts2[n] = '0';
		}
		for (var p = 0; p < len2; p++) {
			newParts2[diff2 + p] = parts2[p] || '0';
		}
		
		// 逐段比较
		for (var i = 0; i < maxLen; i++) {
			// 确保每个部分都是有效的数字字符串
			var part1 = newParts1[i] || '0';
			var part2 = newParts2[i] || '0';
			
			var num1 = parseInt(part1, 10);
			var num2 = parseInt(part2, 10);
			
			// 处理 NaN 情况
			if (isNaN(num1)) num1 = 0;
			if (isNaN(num2)) num2 = 0;
			
			if (num1 > num2) return 1;   // v1 > v2
			if (num1 < num2) return -1; // v1 < v2
		}
		return 0; // v1 == v2
	},
	/**
	 * 是否有更新
	 * @param {*} LocalVersion 
	 * @param {*} MustVersion 
	 * @param {*} MaxVersion 
	 * @returns 
	 */
	"HasUpdate": function(LocalVersion, MustVersion, MaxVersion) {
		// 本地版本 小于 必要版本，需要更新
		if (LauncherSDK.CompareVersions(LocalVersion, MustVersion) < 0) {
			return true;
		}
		// 本地版本 大于 最大版本，需要更新
		if (LauncherSDK.CompareVersions(LocalVersion, MaxVersion) > 0) {
			return true;
		}
		return false;
	},
	/**
	 * 获取ie版本
	 * @returns 
	 */
	"GetIEVersion": function() {
		try {
			var ua = window.navigator.userAgent;
			var msie = ua.indexOf('MSIE ');
			var trident = ua.indexOf('Trident/');
		
			if (msie > 0) {
				// IE 10 or older => return version number
				return parseInt(ua.substring(msie + 5, ua.indexOf('.', msie)), 10);
			} else if (trident > 0) {
				// IE 11 => return version number
				var rv = ua.indexOf('rv:');
				return parseInt(ua.substring(rv + 3, ua.indexOf('.', rv)), 10);
			}
		} catch (e) {
			
		}
		return -1;
	},
	"SetDpiScale": function(dpiScale) {
		LauncherSDK.SetFileCookie("customDpiScale", dpiScale);
	},
	/**
	 * dpi缩放
	 * @returns 
	 */
	"CalculateZoom": function() {		
		// 获取DPI缩放因子
		var dpiScale = 1.0;
		
		var customDpiScale = LauncherSDK.GetFileCookie("customDpiScale");
		if (customDpiScale) {
			dpiScale = parseFloat(customDpiScale);
		}
		var zoomLevel = dpiScale;
		LauncherSDK.dpiScale = dpiScale;
		// 应用缩放
		document.body.style.zoom = zoomLevel;
		if (document.body.style.setProperty) {
			try {
				document.body.style.setProperty('zoom', zoomLevel, null);
			} catch (e) {}
		}
	},
	// 强制退出
	"ForceExit": function() {
		if( LauncherSDK.external_ready) {
			window.external.ForceExit();
		}
	}
}
//C++SDK End=====================================================================================================================================================================
