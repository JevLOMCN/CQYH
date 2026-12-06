///////////////////////////////////////////////////////
// 描述：项目组需要自定义的模块
//
// 版本：v3.0
// 时间：2024-07
//
///////////////////////////////////////////////////////
var globalGameLauncherId = "";
var globalGameId = "";
var globalAppId = "";
var globalBranchId = "";
var globalAreaId = "0";

var env = "prodCQYH";

var LauncherAPI = {
	"currentGameId": "",
	"cacheAreaIndexKey": env + "SelectArea",
	"cacheSettingInfoKey": env + "SettingData",
	"cacheBackDownloadVerKey": env + "BackDownloadVer",
	"cacheBackStatusKey": env + "BackStatus_",
	"cacheBackMsgKey": env + "BackMsg_",
	"cacheExe64Key": env + "Exe64",
	"selectAreaJson": {},
	"zoneCode": "",
	"updating": false,
	"startBackDownloadFlag": false,
	//下载类型 1显示下载  2后台下载
	"downloadType": "1",
	//后台下载状态 0未开始 1进行中 2完成 
	"backDownloadStatus": "0",
	//设置保存 index1=关闭面板操作，index2=Download Speed:限速值,index3=dpi缩放值
	"settingInfo": "0,0:0,1",
	"firstDownload": false,
	"stopFirstDownloading": false,
	"resetGifTimeObj": null,
	// 首包更新完成后，网页自动执行更新
	"htmlAutoUpdate": false,
	"upgradingFlag": false,
	"forceStartGame": true,
	"clickStartGameBtn": false,
	"startingGmaeTimeout": null,
	"exe64Enable": true,
	"moveFile": function() {
		var tmp_bat_path = "./MovePath.bat"
		if (LauncherSDK.IsFileExist(tmp_bat_path)) {
			var ret = LauncherSDK.RunExe(tmp_bat_path, "/q", 0)
			if (ret == 0) {
				//alert("运行成功")
			}
		}
	},
	"init": function() {

		var div_main_clazz = "moveable"
		var btn_min_id = "btn_min"
		var btn_close_id = "btn_close"

        LauncherSDK.Init()
		LauncherAPI.moveFile();
		var tmpExe64Enable = LauncherSDK.GetFileCookie(LauncherAPI.cacheExe64Key)
		if (tmpExe64Enable == "0") {
			LauncherAPI.exe64Enable = false
			$('.ck64_box').removeClass('act');
		}

		LauncherSDK.CalculateZoom();
		LauncherUserCustomFn.Init()
		
		if (!LauncherSDK.areaEnable) {
			var id = "0";
			var launcherId = LauncherConfigInfo.gameLauncherId;
			var branchId = LauncherConfigInfo.gameBranchId;
			var appId = LauncherConfigInfo.gameAppId;
			var subId = "0";
			var meta = {};
			var gameIdV3 = APIHandle.getGameId(appId, branchId);
			LauncherAPI.selectAreaJson = {"id": id, "launcherId": launcherId, "branchId": branchId, "appId": appId, "subId": subId, "meta": meta, "gameIdV3": gameIdV3}
		}
		//APIHandle.token = LauncherSDK.GetToken()
		if (LauncherSDK.GetIEVersion() < 9) {
			setTimeout(function() {
				LauncherSDK.UpdateWindow()
			}, 10);
		}
        // 启动moveable样式的拖动；带 .no-move class 的元素（如返回按钮）不触发拖动
        LauncherSDK.EnableMove(div_main_clazz);
		
		// 注册最小化按钮的响应函数
        var btnMin = document.getElementById(btn_min_id);
		if (btnMin != null) {
			btnMin.onclick = function () {
                LauncherSDK.Minimize();
            }
		}
        // 注册关闭按钮的响应函数
        var btnClose = document.getElementById(btn_close_id);
        if (btnClose != null) {
			btnClose.onclick = function () {
				var list = LauncherAPI.settingInfo
				if (list && LauncherSDK.hasForceExitPage) {
					var trayModeIndex = list.split(",")
					if (trayModeIndex && trayModeIndex[0] == 1) {
						LauncherUserCustomFn.OpenForceExitPage()
					} else {
						LauncherSDK.Close();
					}
				} else {
					LauncherSDK.Close();
				}
            }
        }

		$("#setting_cancel").on('click', function() {
			LauncherUserCustomFn.CloseSetting()
		})


		$("#btn_stop_update").on('click', function() {
			var gameId = LauncherAPI.currentGameId
			if (gameId) {
				LauncherSDK.StopUpdate(gameId)
			} else {
				alert("Please select a game")
			}

		})

		$("#btn_open_dir").on('click', function() {
			var dir = $("#patch_host").text()
			var ret = LauncherSDK.OpenFolder(dir)
			if (ret <= 0) {
				dir = dir.replace("update_pack", "")
				LauncherSDK.OpenFolder(dir)
			}
		})
	},
	"openUrlHandle": function() {
		$(".open-url").off("click").on('click', function(event) {
			event.stopPropagation();
			// 阻止默认行为，例如跳转到href指定的链接
			event.preventDefault();
			var href = $(this).attr("href")
			if (href) {
				var urlWithoutHash = href;
				var loginAppid = $(this).attr("loginAppid")
				if (loginAppid) {
					// 解码 URL（避免 %20 等编码问题）
					urlWithoutHash = decodeURIComponent(urlWithoutHash);
					// 获取 ticket
					var ticket = LauncherSDK.GetTicketForAppid(loginAppid);
					// 判断是否已有查询参数
					var hasParams = /[?&][^=]+=[^&]+/.test(urlWithoutHash);
					// 拼接 ticket
					if (hasParams) {
						urlWithoutHash += "&ticket=" + ticket;  // 已有参数，用 & 追加
					} else {
						urlWithoutHash += "?ticket=" + ticket;  // 没有参数，用 ? 开头
					}
				}
				// 重新添加哈希部分（如果存在）
				var finalUrl = urlWithoutHash;
				// 打开链接
				LauncherSDK.OpenURL(finalUrl);
			}

		})
	},
	"forceClose": function() {
		var files = "Binaries\\Win64\\MMOGame.exe,Binaries\\Win32\\MMOGame.exe,SDO\\sdologin\\sdologin.exe"
		var exePath = "ResourceUnlocker.exe"
		if (LauncherSDK.IsFileExist(exePath)) {
			var ret = LauncherSDK.RunExe(exePath, files, 1)
			if (ret == 0) {
				//alert("运行成功")
			}
		}
	},
	"startGame": function () {
		if (!LauncherAPI.selectAreaJson.id) {
			alert("Please select a server")
			LauncherAPI.clickStartGameBtn = false
			return
		}
		
		var serverVerCode = LauncherAPI.getServerLatestVerCode()
		if (serverVerCode <= 0) {
			alert("Coming soon. Please check the latest official announcements.")
			LauncherAPI.clickStartGameBtn = false
			return
		}
		
		var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
		var dir = gameInfo.localPath
		var gameId = gameInfo.gameId
		var appId = gameInfo.appId
		var branchId = gameInfo.branchId
		var cut = LauncherSDK.ChangeToAnotherGameConfig(gameId, dir, appId, branchId)
		if (!cut) {
			alert(gameName + " failed to switch")
			LauncherAPI.clickStartGameBtn = false
			LauncherAPI.btnStatusChange("startGame")
			return
		}
		LauncherAPI.updating = false
		var updateFlag = LauncherAPI.updateGame()
		if (updateFlag > 0) {
			LauncherAPI.clickStartGameBtn = false
			return
		}
		var localVerCode = this.getLocalVerCode()
		if (serverVerCode != localVerCode) {
			var minVersion = LauncherAPI.getMinVersion()

			if (localVerCode < minVersion) {
				alert("Local version is too old to update. Please download the latest client from the official website or use Repair Client.")
				LauncherAPI.clickStartGameBtn = false
				LauncherAPI.btnStatusChange("startGame")
				return;
			}
		}

		// 游戏参数
		var params = ""
		var meta = LauncherAPI.selectAreaJson.meta
		var metaJson = {}
		// The checkbox is the source of truth: V3OS=64 makes Launcher.dat run GameExe64 (Win64),
		// no flag runs GameExe (Win32). Read it from the DOM so it can never disagree with what is shown.
		LauncherAPI.exe64Enable = $('.ck64_box').hasClass('act')
		var os = LauncherAPI.exe64Enable ? "V3OS=64 " : ""
		try {
			metaJson = meta
			var originMeta =$.parseJSON(meta.originMeta)
			var ips = metaJson['address'].split("#"),
                    ServerIP1 = ips[0].split(":")[0],
                    ServerPort1 = ips[0].split(":")[1],
                    ServerIP2 = ips[1].split(":")[0],
                    ServerPort2 = ips[1].split(":")[1];
			var mapAreaID = metaJson['mapAreaid'] == null ? metaJson['areaid'] : metaJson['mapAreaid']
			var mapGroupID = metaJson['mapGroupid'] == null ? metaJson['groupid'] : metaJson['mapGroupid']
			var groupname = originMeta['groupname'] == null ? metaJson['groupname'] : originMeta['groupname']
			var starter = originMeta['starter']
			params = os + "-sdot -dx11 -ip=" + mapAreaID + "," + mapGroupID + "," +
								ServerIP1 + "," + ServerPort1 + "," + ServerIP2 + "," + ServerPort2 + "," + 
								groupname
		} catch(e) {
		}

		var gameId = gameInfo.gameId
		LauncherSDK.StartGame(gameId, params)
		var tmp_area_id = LauncherAPI.selectAreaJson.id
		LauncherSDK.SetFileCookie(LauncherAPI.cacheAreaIndexKey, tmp_area_id, 30);
		$("#last_area_name").text($("#current_area_name").text())
		// Honour the "close button" setting: first value of settingInfo is 0 = minimize to tray, 1 = exit program.
		var closeMode = String(LauncherAPI.settingInfo || "0").split(",")[0]
		if (closeMode == "1") {
			setTimeout(function() { LauncherSDK.Close() }, 300)
		} else {
			LauncherSDK.Minimize();
		}
	},
	"defalutClickArea": function() {
		var areaId = LauncherSDK.GetFileCookie(LauncherAPI.cacheAreaIndexKey)
		if (!areaId || !$(".server_item[id='"+areaId+"']").length) {
			// no saved server yet: pick the first real entry (skip the new_ duplicates)
			areaId = $(".server_item").filter(function(){ return (this.id || "").indexOf("new_") !== 0 }).first().attr("id")
		}
		if (areaId) {
			var areaObj = $(".server_item[id='"+areaId+"']")
			if (areaObj && areaObj.html()) {
				areaObj.click()

				$('#server_confirm_btn').click();
				$("#last_area_name").text($("#current_area_name").text());
				var ParentId = areaObj.attr("ParentId")
				$("#"+ParentId).click();
			}

		}
	},
	"selectServer": function(el) {
		var id = $(el).attr("id");
		var mpId = $(el).attr("mpId");
		var launcherId = $(el).attr("launcherId");
		var branchId = $(el).attr("branchId");
		var appId = $(el).attr("appId");
		var subId = $(el).attr("subId");
		var meta = game_meta_params[mpId];
		var gameIdV3 = APIHandle.getGameId(appId, branchId);
		LauncherAPI.currentGameId = gameIdV3
		LauncherAPI.selectAreaJson = {"id": id, "launcherId": launcherId, "branchId": branchId, "appId": appId, "subId": subId, "meta": meta, "gameIdV3": gameIdV3}
		if (LauncherAPI.clickStartGameBtn) {
			LauncherAPI.clickStartGameBtn = false
			if (LauncherAPI.startingGmaeTimeout) {
				clearTimeout(LauncherAPI.startingGmaeTimeout)
				LauncherAPI.startingGmaeTimeout = null
			}
		}
		if (LauncherSDK.areaUpdateEnable) {
			globalAreaId = subId
		}
		LauncherAPI.versionRender()
	},
	"loadScript": function (url) {
		var script = document.createElement('script');
		script.type = 'text/javascript';
		script.src = url;
		document.body.appendChild(script);
	},
	"versionRender": function () {
		var localVerCode = LauncherAPI.getLocalVerCode()
		var serverVerCode = LauncherAPI.getServerLatestVerCode()
		var minVer = LauncherAPI.getMinVersion()

		if (localVerCode > 0 && minVer > localVerCode) {
			alert("Local version is too old. Please use the [Repair Client] function to update.")
			$("#btn_repair_setting").click()
			LauncherAPI.updating = false
			LauncherAPI.btnStatusChange("startUpdate")
			return
		}
		if (LauncherAPI.updating) {
			LauncherAPI.btnStatusChange("updating")
			return
		}
		if (LauncherSDK.HasUpdate(localVerCode, serverVerCode, $("#maxVersionVal").text())) {
			LauncherAPI.updating = false
			LauncherAPI.btnStatusChange("startUpdate")
			if (LauncherAPI.htmlAutoUpdate) {
				LauncherAPI.htmlAutoUpdate = false
				$('#btn_update_new_n').click()
			}
		} else {
			LauncherAPI.htmlAutoUpdate = false
			LauncherAPI.btnStatusChange("startGame")
		}
	},
	"newVersionRender": function () {
		var code = LauncherAPI.zoneCode
		var localVerCode = LauncherSDK.GetNewLocalCurVer(LauncherAPI.currentGameId, code)
		localVerCode = (localVerCode.split('.')[3])*1
		var serverVerCode = this.getServerLatestVerCode()
		var minVer = this.getMinVersion()
		if (localVerCode > 0 && minVer > localVerCode) {
			alert("Local version is too old. Please use the [Repair Client] function to update.")
			$("#btn_repair_setting").click()
			LauncherAPI.updating = false
			LauncherAPI.btnStatusChange("startUpdate")
			return
		}
		if (LauncherAPI.updating) {
			LauncherAPI.btnStatusChange("updating")
			return
		}
		if (LauncherSDK.HasUpdate(localVerCode, serverVerCode, $("#maxVersionVal").text())) {
			LauncherAPI.updating = false
			LauncherAPI.btnStatusChange("startUpdate")
			if (LauncherAPI.htmlAutoUpdate) {
				LauncherAPI.htmlAutoUpdate = false
				$('#btn_update_new_n').click()
			}
		} else {
			LauncherAPI.htmlAutoUpdate = false
			LauncherAPI.btnStatusChange("startGame")
		}
	},
	"boolFirstDownload": function() {
		var localVerCode = this.getLocalVerCode()
		var serverVerCode = this.getServerLatestVerCode()
		if (localVerCode <= 0 && serverVerCode > localVerCode) {
			if (LauncherAPI.firstDownload) {
				return true;
			}
			//alert("本地版本0，第一次下载")
			if (LauncherAPI.currentGameId) {
				LauncherAPI.firstDownload = true;
				$("#newVersion").text("Start download")
				var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
				if (gameInfo) {
				  var repairDir = ".\\" + gameInfo.localPath;
				  var ret = LauncherSDK.RepairClient(LauncherAPI.currentGameId, repairDir, LauncherAPI.zoneCode);
				} else {
				  alert("Game not found")
				}
			  } else {
				alert("Please select a game")
			  }
			return true;
		}
		return false;
	},
	"updateGame": function() {

		if (LauncherAPI.forceStartGame) {
			return 0;
		}
		if (LauncherAPI.boolFirstDownload()) {
			LauncherAPI.forceClose()
			LauncherAPI.updating = true
			LauncherAPI.btnStatusChange("updating")
			return
		}
		var localVerCode = this.getLocalVerCode()
		var minVer = this.getMinVersion()
		if (localVerCode > 0 && minVer > localVerCode) {
			alert("Local version is too old. Please use the [Repair Client] function to update.")
			$("#btn_repair_setting").click()
			return
		}
		if (LauncherAPI.updating) {
			LauncherAPI.btnStatusChange("updating")
			return;
		}

		try {
			if (LauncherAPI.startBackDownloadFlag) {
				LauncherAPI.stopDownload()
				LauncherAPI.startBackDownloadFlag = false
			}
		} catch (e) {
		}

		// 更新开始前，显示 "本地版本 更新至 最新版本"（本地版本取 view 字段，如 1.0.5.9x）
		var localVerView = ""
		try {
			localVerView = LauncherSDK.GetLocalCurVerView(LauncherAPI.currentGameId, LauncherAPI.zoneCode) || ""
		} catch (e) {
			localVerView = ""
		}
		if (!localVerView || localVerView == "0.0.0.0") {
			localVerView = $("#localVersionOriginalVal").text()
		}
		var remoteView = $("#viewVersionVal").text()
		if (localVerView && remoteView && localVerView !== remoteView) {
			LauncherAPI.forceClose()
			$("#newVersion").text(localVerView + " to " + remoteView)
		}

		var bRet = LauncherSDK.StartUpdate(LauncherAPI.currentGameId, globalAreaId, LauncherAPI.zoneCode)
		if (bRet > 0) {
			LauncherAPI.updating = true
			// 更新中
			LauncherAPI.btnStatusChange("updating")
			LauncherAPI.getServerLatestVerCode()
		} else {
			//LauncherSDK.StartBackDownload(LauncherAPI.currentGameId, "0", LauncherAPI.zoneCode)
		}
		return bRet
	},
	"stopUpdateGame": function() {
		if (LauncherAPI.updating) {
			LauncherAPI.updating = false

			LauncherAPI.stopDownload()

			return;
		} else {
			LauncherAPI.versionRender()
		}
	},
	"stopDownload": function() {
		if (LauncherAPI.firstDownload) {
			LauncherAPI.firstDownload = false;
			LauncherAPI.stopFirstDownloading = true;
			LauncherAPI.btnStatusChange("stopUpdating")
			LauncherSDK.CancelRepairClient(LauncherAPI.currentGameId, LauncherAPI.zoneCode)
			return
		}
		LauncherAPI.btnStatusChange("stopUpdating")
		LauncherSDK.StopUpdate(LauncherAPI.currentGameId)
		var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
		var dir = gameInfo.localPath
		var gameId = gameInfo.gameId
		var appId = gameInfo.appId
		var branchId = gameInfo.branchId
		var cut = LauncherSDK.ChangeToAnotherGameConfig(gameId, dir, appId, branchId)

		// 立即刷新一次本地版本显示
		try {
			var localVerView = LauncherSDK.GetLocalCurVerView(LauncherAPI.currentGameId, LauncherAPI.zoneCode) || ""
			if (localVerView && localVerView != "0.0.0.0") {
				$("#newVersion").text(localVerView)
			} else {
				LauncherAPI.getLocalVerCode()
			}
		} catch (e) {}

		function getRandomInt(min, max) {
			return Math.floor(Math.random() * (max - min + 1)) + min;
		}
		var randomNumber = getRandomInt(3000, 4000);
		setTimeout(function() {
			LauncherAPI.versionRender()
			if (!LauncherAPI.stopFirstDownloading) {
				LauncherAPI.btnStatusChange("startUpdate")
			}
		}, randomNumber);
	},
	"getLocalVerCode": function (code) {
		if (!code) {
			code = LauncherAPI.zoneCode
		}
		var localVersion = "0.0.0.0"
		if (LauncherAPI.forceStartGame) {
			localVersion = "0.0.0.1"
		} else {
			localVersion = LauncherSDK.GetLocalCurVer(LauncherAPI.currentGameId, code)
		}
		$("#localVersionOriginalVal").text(localVersion)
		localVersion = (localVersion.split('.')[3])*1
		$("#localVersionVal").text(localVersion)
		return localVersion;
	},
	"getServerLatestVerCode": function () {
		var version = {}
		if (LauncherAPI.forceStartGame) {
			var tmpView = $("#newVersion").text() || "---"
			version = {
				"must": "0.0.0.1",
				"max": "0.0.0.1",
				"min": "0.0.0.0",
				"view": tmpView,
				"back": "0.0.0.0"
			}
		} else {
			version = APIHandle.getRemoteVersion(null, globalAppId, globalBranchId, globalAreaId)
		}

		var must = version.must
		var view = version.view
		if (!view) {
			view = must
		}
		// 读取本地游戏版本号（view字段，如 1.0.5.9x），优先用于显示
		var localGameView = ""
		try {
			localGameView = LauncherSDK.GetLocalCurVerView(LauncherAPI.currentGameId, LauncherAPI.zoneCode) || ""
		} catch (e) {
			localGameView = ""
		}
		if (!localGameView || localGameView == "0.0.0.0") {
			// 没有本地游戏版本，使用LocalCurVer
			localGameView = $("#localVersionOriginalVal").text()
		}
		if (!localGameView || localGameView == "0.0.0.0") {
			$("#newVersion").text("Updating base version");
			$("#viewVersionVal").html("Updating base version")
		} else {
			// 默认显示本地游戏版本号（如 1.0.5.9x，更新过程中会被 updateGame 覆盖）
			$("#newVersion").text(localGameView);
			$("#viewVersionVal").html(view)
		}
		$("#minVersionVal").html(version.min)
        $("#mustVersionVal").html(version.must)
		$("#maxVersionVal").text(version.max)
		return (must.split('.')[3])*1
	},
	"getMinVersion": function () {
		var min = $("#minVersionVal").text()
		if (!min) {
			min = "0.0.0.0"
		}
		return (min.split('.')[3])*1
	},
	"btnStatusChange": function(typeCode) {
		// $(".update_box").hide()
		// 新增合并提示
		LauncherAPI.upgradingFlag = false;
		$('#updateTips').hide()
		$(".begin_box").hide()
		$(".btn_status").hide()
		$(".update_box").show()
		if (typeCode == "startUpdate") {
			LauncherAPI.resetProgress()
			// 开始更新
			$(".update_box").show()
			$(".btn_update_new_box").show()
			$("#download_speed").text("")
		} else if (typeCode == "updating") {
			// 更新中
			$(".update_box").show()
			$(".btn_cancel_new_box").show()
			LauncherAPI.resetGif();
		} else if (typeCode == "stopUpdating") {
			// 停止更新中 过程状态
			$(".update_box").show()
			$(".btn_canceling_new_box").show()
		} else if (typeCode == "startGame") {
			LauncherAPI.resetProgress()
			// 开始游戏
			$(".begin_box").show()
			$(".btn_begin_box").show()
			$("#download_speed").text("")
			LauncherAPI.stopResetGif();
			setTimeout(function() {
				var ctrlProgress = document.getElementById("bar_line");
				if (ctrlProgress) {
					ctrlProgress.style.width = 100 + "%";
				}
				var ctrlProgressNum = document.getElementById("ProgressNum");
				if (ctrlProgressNum) {
					ctrlProgressNum.innerText = 100 + "%";
				}
			}, 750);
		} else if (typeCode == "startingGame") {
			// 游戏启动中
			$(".begin_box").show()
			$(".starting_game_box").show()
		} else if (typeCode == "upgrading") {
			LauncherAPI.upgradingFlag = true;
			// 新增合并提示
			$('#updateTips').show()
			$(".update_box").show()
			$(".btn_upgrading_new_box").show()
			$("#download_speed").text("")
		} else if (typeCode == "maintained") {
			// 维护中
			$(".begin_box").show()
			$(".btn_begin_box").hide()
      		$(".ending_box").show()
		} else if (typeCode == "unMaintained") {
			// 非维护中，开始游戏
			$(".begin_box").show()
			$(".btn_begin_box").show()
      		$(".ending_box").hide()
		}
	},
	"btnRepairStatusChange": function(typeCode) {
		$(".repair_btn").hide()
		if (typeCode == "checking") {
			$(".repair_btn").eq(0).show()
		} else if (typeCode == "downloading") {
			$(".repair_btn").eq(2).show()
		} else if (typeCode == "downloadSuccess") {
			$(".repair_btn").eq(1).show()
		}
	},
    "hasBackDownload": function() {
        var ret = false
        var must = $("#mustVersionVal").html()
        var back = $("#backVersionVal").html()

		var backStatus = LauncherSDK.GetFileCookie(LauncherAPI.cacheBackStatusKey + back)

		if (backStatus && backStatus == 1) {

			LauncherUserCustomFn.BackDownloadSuccess()
			return ret;
		}
        if (must && back) {
            var mustVersion = (must.split('.')[3])*1
            var backVersion = (back.split('.')[3])*1
			var localVersion = LauncherAPI.getLocalVerCode()
			
			if (localVersion == mustVersion && backVersion > mustVersion) {
				ret = true
			}
        }

		var skipMsg = LauncherSDK.GetFileCookie(LauncherAPI.cacheBackMsgKey + back)
		if (skipMsg > 0) {
		  $(".setting_tips_icon").hide()
		  $(".tips_icon").hide()
		  $("#back_version_msg").addClass('act');
		} else {
			if (ret) {
				$(".setting_tips_icon").show()
				$(".tips_icon").show()
			} else {
				$(".setting_tips_icon").hide()
				$(".tips_icon").hide()
			}
		}
        return ret
    },
	"getBackSize": function() {
		APIHandle.getBackSize()
		var size = $("#backSizeVal").html()
		if (!size) {
			size = 0
		}
		size = size * 1
		return size
	},
	"startBackDownload": function() {
		LauncherAPI.startBackDownloadFlag = true
		var ret = LauncherSDK.StartBackDownload(LauncherAPI.currentGameId, "0", LauncherAPI.zoneCode)
		if (ret <= 0) {
			LauncherAPI.startBackDownloadFlag = false
		}
		return ret;
	},
	"setTrayMode": function(flag) {
		LauncherSDK.SetTrayMode(flag)
	},
	"refreshArea": function() {
		APIHandle.getServerList(globalGameLauncherId, globalAppId, globalBranchId)
	},
	"openSetting": function() {
		// 初始化下载地址
		var dir = LauncherSDK.GetInstallDir()
		dir += "update_pack"
		$("#patch_host").text(dir)
	},
	"saveSetting": function() {
		var trayMode = $('.ck_box.act').eq(0).attr("data")
		var speedMode = $(".dk_box.act").eq(0).attr("data")
		var speedVal = 0
		if (speedMode == 2) {
			speedVal = $("#speed_limit").val()
		}
		LauncherSDK.SetTrayMode(trayMode)
		LauncherSDK.SetLimitSpeed(speedVal)
		
		var trayModeIndex = trayMode == "1" ? 0 : 1
		var speedModeIndex = speedMode == "1" ? 0 : 1
		var dpiIndex = $('.dpi_box').index($('.dpi_box.act').first());
		LauncherAPI.settingInfo = trayModeIndex + "," + speedModeIndex + ":" + speedVal + "," + dpiIndex
		LauncherSDK.SetFileCookie(LauncherAPI.cacheSettingInfoKey, LauncherAPI.settingInfo, 30)

		// 自定义dpi
		var dpiScale = $('.dpi_box.act').eq(0).attr("data")
		LauncherSDK.SetDpiScale(dpiScale)
	},
	"initSetting": function() {
		var data = LauncherSDK.GetFileCookie(LauncherAPI.cacheSettingInfoKey)
		if (data == null) {
			data = LauncherAPI.settingInfo
		}
		if (data) {
			var list = data.split(",")
			if (list.length >= 2) {
				LauncherAPI.settingInfo = data
				$('.ck_box').removeClass('act');
				$('.dk_box').removeClass('act');
				var trayModeIndex = list[0]
				$('.ck_box').eq(trayModeIndex).addClass('act');

				var speedModeList = list[1].split(":")
				$('.dk_box').eq(speedModeList[0]).addClass('act');
				if (speedModeList[0] > 0) {
					$("#speed_limit").val(speedModeList[1])
				}
				var trayMode = $('.ck_box.act').eq(0).attr("data")
				var speedMode = $(".dk_box.act").eq(0).attr("data")
				var speedVal = 0
				if (speedMode == 2) {
					speedVal = $("#speed_limit").val()
				}
				LauncherSDK.SetTrayMode(trayMode)
				LauncherSDK.SetLimitSpeed(speedVal)

				// 自定义dpi
				var dpiIndex = list[2]
				if (dpiIndex == null) {
					dpiIndex = 1
				}
				$('.dpi_box').removeClass('act');
				$('.dpi_box').eq(dpiIndex).addClass('act');
			}
		}
	},
	"resetProgress": function() {
		$("#download_size").html("");
		var progress = 0
		var ctrlProgress = document.getElementById("bar_line");

		if (ctrlProgress) {
			ctrlProgress.style.width = progress + "%";
		}

		var ctrlProgressNum = document.getElementById("ProgressNum");
		if (ctrlProgressNum) {
			ctrlProgressNum.innerText = progress.toString() + "%";
		}
	},
	"resetGif": function() {
		if (LauncherAPI.resetGifTimeObj) {
			clearInterval(LauncherAPI.resetGifTimeObj);
		}
		var imgElement = document.getElementById("bar_line_img");
		if (!imgElement) {
			return
		}
		$("#bar_line_div").hide();
		$("#bar_line_img").show();
		var src = "images/bar_bg.gif";
		imgElement.src = "";  // 先清空
		LauncherAPI.resetGifTimeObj = setInterval(function() {
			imgElement.src = src;  // 重新设置
		}, 500);  // 10ms 延迟确保生效
	},
	"stopResetGif": function() {
		if (LauncherAPI.resetGifTimeObj) {
			clearInterval(LauncherAPI.resetGifTimeObj);
		}
		$("#bar_line_div").show();
		$("#bar_line_img").hide();
	}
}


var LauncherUserCustomFn = {
	"Init": function() {
		globalGameLauncherId = LauncherConfigInfo.gameLauncherId;
		globalGameId = LauncherConfigInfo.gameAppId;
		globalAppId = LauncherConfigInfo.gameAppId;
		globalBranchId = LauncherConfigInfo.gameBranchId;

		APIHandle.setEnableCDNAuth(false)
		APIHandle.getGameList(globalGameLauncherId)
		if (LauncherSDK.areaEnable) {
			APIHandle.getServerList(globalGameLauncherId, globalAppId, globalBranchId)
		}
		var gameId = APIHandle.getGameId(globalAppId, globalBranchId)
		LauncherAPI.zoneCode = APIHandle.getZoneCode(globalAppId, globalBranchId)
		LauncherAPI.currentGameId = gameId
		var gameInfo = LauncherGameInfo[gameId]
		var dir = gameInfo.localPath
		var gameId = gameInfo.gameId
		var appId = gameInfo.appId
		var branchId = gameInfo.branchId
		var cut = LauncherSDK.ChangeToAnotherGameConfig(gameId, dir, appId, branchId)
		if (!cut) {
			alert(gameName + " failed to switch")
			return
		}
		LauncherAPI.versionRender()

		var localVerCode = $("#localVersionVal").text()
		var minVer = LauncherAPI.getMinVersion()

		if (localVerCode > 0 && minVer < localVerCode) {
			LauncherAPI.defalutClickArea()
		}
		
		LauncherAPI.initSetting()
		
		//LauncherSDK.SetFileCookie(LauncherAPI.cacheBackDownloadVerKey + $("#backVersionVal").text(), 0, 1)
		var backProgress = LauncherSDK.GetFileCookie(LauncherAPI.cacheBackDownloadVerKey + $("#backVersionVal").text())
		if (backProgress) {
			$("#back_bar_line").css("width", backProgress + "%")
			$("#back_bar_num").text(backProgress + "%")
		}

		LauncherUserCustomFn.ShowAccount()
	},
	"ShowAccount": function() {
		try {
			var userInfoStr = LauncherSDK.GetUserInfo()
			if (userInfoStr && userInfoStr != "") {
				var userInfo = $.parseJSON(userInfoStr)
				var username = userInfo.username
				if (username) {
					$("#has_account_name").text(username)
				}
				
			}
		} catch (e) {
			
		}
	},
	"BackDownloadStart": function() {
		$("#bakc_download_remaining_time").show()
		$("#bakc_download_remaining_time_success").hide()

		$("#back_download_msg_success").hide()
		$("#back_download_msg").show()

		$("#back_speed").show()
		$("#back_download_size").show()
	},
	"BackDownloadSuccess": function() {
		var backVersion = $("#backVersionVal").text()
		LauncherSDK.SetFileCookie(LauncherAPI.cacheBackStatusKey + backVersion, 1)

		$("#bakc_download_remaining_time").hide()
		$("#bakc_download_remaining_time_success").show()
		
		$("#back_download_msg_success").show()
		$("#back_download_msg").hide()

		$("#back_speed").hide()
		$("#back_download_size").hide()

		$(".back_down_btn").hide()
		$("#down_patch_over").show()

		$(".setting_tips_icon").hide()
		$(".tips_icon").hide()

		var ctrlProgressNum = ctrlProgressNum = document.getElementById("back_bar_num");

		if (ctrlProgressNum) {
			ctrlProgressNum.innerText = "100%";
		}
	},
    /**
     * 更新速度
     * @param {*} gameid 
     * @param {*} strDownloadSpeed 
     */
    "UpdateDownloadSpeed": function(gameid, strDownloadSpeed) {
		if (LauncherAPI.downloadType == "2") {
			$("#back_speed").text(strDownloadSpeed);
		} else {
			$("#download_speed").html("Speed: " + strDownloadSpeed);
		}
    },
    /**
     * 剩余时间
     */
    "UpdateDownloadRemainingTime": function(gameid, strDownloadRemainingTime) {
		if (LauncherAPI.downloadType == "2") {
			$("#bakc_download_remaining_time").text("Time left: " + strDownloadRemainingTime);
		} else {
			$("#download_remaining_time").html("Time left: " + strDownloadRemainingTime);
		}

    },
	"UpdateDownloadedSize": function(gameid, strDownloadedSize) {
		if (LauncherAPI.stopFirstDownloading || window.repairStatus) {
			return
		}

		if (!LauncherAPI.updating) {
			return
		}

		if (LauncherAPI.downloadType == "2") {
			strDownloadedSize = " ( " + strDownloadedSize + " ) " 
			$("#back_download_size").text(strDownloadedSize)
		} else {
			$("#download_size").html(strDownloadedSize);
		}
	},
    /**
     * 更新下载 进度条显示
     * @param {*} gameid 
     * @param {*} progress 
     * @param {*} taskName 
     */
    "SetProgress": function(gameid, progress, taskName) {
    	if( progress == -1 ) {
			LauncherUserCustomFn.SetInfo(gameid, taskName);
		}else {
			var ctrlProgress = document.getElementById("bar_line");
			if (LauncherAPI.downloadType == "2") {
				ctrlProgress = document.getElementById("back_bar_line");
			}
			if (ctrlProgress == null || progress < 0) {
				return;
			}
			if (ctrlProgress) {
					ctrlProgress.style.width = progress + "%";						
			}
	
			var ctrlProgressNum = document.getElementById("ProgressNum");
			if (LauncherAPI.downloadType == "2") {
				ctrlProgressNum = document.getElementById("back_bar_num");
			}
			if (ctrlProgressNum == null || progress < 0) {
				return;
			}
			if (ctrlProgressNum) {
				ctrlProgressNum.innerText = progress.toString() + "%";
			}	
		}
		if(progress == 100) {
			if (LauncherAPI.downloadType == "2") {
				LauncherUserCustomFn.BackDownloadSuccess()
			} else {
				if(!LauncherAPI.firstDownload) {
					// 下载进度达到100% 准备升级显示 更新中
					LauncherAPI.btnStatusChange("upgrading")
				}
			}
			LauncherSDK.UpdateWindow();
		}
    },
    /**
     * 更新下载 消息文案
     * @param {*} gameid 
     * @param {*} info 
     */
    "SetInfo": function(gameid, info) {

		if (info.search("全区相关资源已为最新") !== -1) {
			return
		}

        var ctrlMessage = window.document.getElementById("newVersion");
		
		if (LauncherAPI.downloadType == "2") {
			ctrlMessage = document.getElementById("back_download_msg");
		}
		if (ctrlMessage == null) {
			return;        
		}

		if (LauncherAPI.downloadType == "1" && !LauncherAPI.updating) {
			return;
		}

		var nMaxLen = 55;
		if (LauncherAPI.downloadType == "2") {
			nMaxLen = 55;
		}
		
		if (info != null && info.length > nMaxLen) {
			info = info.substr(0, nMaxLen - 3) + "...";
		}
        if (ctrlMessage) {
            ctrlMessage.innerText = info;
        }

    },
    /**
     * 禁止按钮操作
     * 正在更新的时候C++会回调这个方法
     * @param {*} gameid 
     */
    "DisableStart": function(gameid) {
        var btn_start = document.getElementById("btn_start");
        var btn_start_disable = document.getElementById("btn_start_disable");
        btn_start.style.display = "none";
        btn_start_disable.style.display = "block";
    },
    /**
     * 启用按钮操作
     * 更新完成C++会回调这个方法
     * @param {*} gameid 
     */
    "EnableStart": function(gameid) {
		if (window.repairStatus) {
			window.repairStatus = false
			LauncherAPI.forceStartGame = false
			$("#download_repair").html("All local files were repaired successfully.")
			LauncherAPI.htmlAutoUpdate = true
			LauncherAPI.newVersionRender()
			LauncherAPI.btnRepairStatusChange("downloadSuccess")
			return
		}
		if(LauncherAPI.firstDownload) {
			LauncherAPI.updating = false
			LauncherAPI.firstDownload = false
			LauncherAPI.htmlAutoUpdate = true
			LauncherAPI.newVersionRender()
			return
		}
		LauncherAPI.updating = false
        LauncherAPI.versionRender()

		LauncherAPI.defalutClickArea()
    },
    /**
     * 开始Launcher更新逻辑
     */
    "beginPreUpdate": function(localVerCode, serverVerCode) {
        pageJs.progressBarShow()
		// 打开启动游戏
		$(".begin_box ").hide()
    },
    /**
     * Launcher更新结束逻辑
     */
    "endPreUpdate": function() {
        // 完成前置更新下载
        document.getElementById("gameControl").style.visibility = "visible"
        // alert("启动器更新成功")
        pageJs.progressBarHide()
        LauncherAPI.clickDefaultGame()
    },
	/**
	 * (完整性修复)更新单个文件进度
	 */
	"RepairSingleProgress": function(progress) {
		if (LauncherAPI.stopFirstDownloading || LauncherAPI.firstDownload) {
			return
		}

		if ($("#repair_type").attr("isDownload") != 1) {
			var preTxt = "Current file"
			$("#single_file_pro").text( "[" + preTxt + ":" + progress + "%]");
		}
	},
	/**
	 * (完整性修复)更新总进度
	 */
	"RepairTotalProgress": function(progress, isDownload) {
		if (LauncherAPI.stopFirstDownloading) {
			return
		}
		$("#repair_type").text((isDownload ? "Downloading: " : "Checking file integrity: "))
		$("#repair_type").attr("isDownload", isDownload ? "1" : "-1")
		if (LauncherAPI.firstDownload) {
			if (progress > 100) {
				progress = 99.99
			}

			LauncherUserCustomFn.SetProgress(0, progress, "")
			return
		}
		//$("#repair_total_progress").html("更新Total progress: " + progress + "，检查/下载：" + (isDownload ? "下载" : "检查"));
		
		$("#patch_progress_plastic_num").text(progress)
		var progresstTxt = "Total progress: " + progress + "%"
		$("#patch_progress_num").text(progresstTxt)
		$("#patch_progress_line").css("width", progress + "%")
		
		if (isDownload && progress == 100) {
			LauncherAPI.btnRepairStatusChange("downloading")
		}
	},
	/**
	 * (完整性修复)更新当前正在处理的文件名
	 */
	"RepairCurFileName": function(curFileName) {
		if (LauncherAPI.stopFirstDownloading) {
			return
		}
		var nMaxLen = 30;
		var len = 0;
		var lastSlashIndex = curFileName.lastIndexOf('\\');
		curFileName = curFileName.substring(lastSlashIndex + 1);
		if (curFileName != null && (len = curFileName.length) > nMaxLen) 
		{
			curFileName = curFileName.substr(len - nMaxLen, len) + "...";
		}
		if (LauncherAPI.firstDownload) {
			var preTxt = "" + ($("#repair_type").text() || "Checking file integrity: ")
			var singleFile = "<span id='first_download_single_file_pro'></span>"
			$("#newVersion").html( preTxt + curFileName + singleFile);
			return
		}
		var preTxt = $("#repair_type").text() || "Checking file integrity: "
		var singleFile = "<span id='single_file_pro'></span>"
		if ($("#repair_type").attr("isDownload") == 1) {
			singleFile = ""
		}
		$("#download_repair").html(preTxt + curFileName + singleFile);
	},
	/**
	 * 取消修复结果
	 */
	"CancelRepairClientResult": function() {
		if (LauncherAPI.stopFirstDownloading) {
			LauncherAPI.stopFirstDownloading = false;
			LauncherAPI.btnStatusChange("startUpdate")
		}
	},
    /**
     * 找不到补丁包，需要Repair Client
     */
    "NeedRepairClient": function() {
		alert("Local game version is invalid. Please use the [Repair Client] function to repair.")
		if (LauncherAPI.updating) {
			LauncherAPI.stopUpdateGame()
		}
		$("#btn_repair_setting").click()
    },
	/**
	 * Start download类型
	 * @param {*} type showDownload：正常更新下载；backDownload后台预下载
	 */
	"StartDownloadType": function(gameId, type) {
		if ("showDownload" == type) {
			LauncherAPI.downloadType = "1"
			LauncherAPI.btnStatusChange("updating")
			//alert(gameId + "正常更新下载")
		} else if ("backDownload" == type) {
			LauncherAPI.downloadType = "2"
			LauncherAPI.backDownloadStatus = "1"
			LauncherUserCustomFn.BackDownloadStart()
			//alert(gameId + "开始后台预下载")
		}
		
	},
	/**
	 * 打开设置
	 */
	"OpenSetting": function() {
		$("#btn_sever_setting").click();
	},
	/**
	 * 强制退出页面
	 */
	"OpenForceExitPage": function()	{
		if (LauncherAPI.upgradingFlag) {
			$("#mask_merge").show()
			$("#has_merge_out").click(function() {
				LauncherSDK.ForceExit()
			})
			$("#has_repair_wait").click(function() {
				$("#mask_merge").hide()
			})
			return 1
		} else {
			LauncherSDK.SetTrayMode(0)
			LauncherSDK.Close()
		}
		return 0
	},
	/**
	 * 关闭设置
	 */
	"CloseSetting": function() {
		$(".mask_close").click();
	},
	/**
	 * 核心区域，不会镂空
	 * @returns x轴开始点，x轴结束点，y轴开始点，y轴结束点;  返回空字符串不开启此功能 
	 */
	"getCoreAreaXY": function() {
		var dpiScale = LauncherSDK.dpiScale;
		var xS = 82 * dpiScale;
		var xE = 1259 * dpiScale;
		var yS = 55 * dpiScale;
		var yE = 796 * dpiScale;
		return xS + "," + xE + "," + yS + "," + yE
	},
	/**
	 * 渲染版本
	 * @param {} version 
	 */
	"renderVersion": function(version) {
		$("#minVersionVal").html(version.min)
        $("#mustVersionVal").html(version.must)
		if (!$("#backVersionVal").text()) {
			$("#backVersionVal").html(version.back)
		}
		$("#maxVersionVal").text(version.max)
        try {
            LauncherAPI.hasBackDownload()
        } catch(e) {

        }
	},
	"OnBusinessCodeHandle": function(code) {
		if ("1" == code) {
			if(LauncherAPI.firstDownload) {
				LauncherUserCustomFn.EnableStart()
				return
			}
			if (window.repairStatus) {
				window.repairStatus = false
				LauncherAPI.htmlAutoUpdate = true
				LauncherAPI.newVersionRender()
				LauncherAPI.btnRepairStatusChange("downloadSuccess")
			}
		} else if ("2" == code) {
			if (LauncherAPI.downloadType == "2") {
				$("#down_patch_stop").click()
			} else {
				$('#btn_cancel_new_n').click()
			}
		}
	},
	"OnSwitchAccountCallback": function() {
		LauncherUserCustomFn.ShowAccount()
	},
	"OnError": function(gameid, nErrorId) {
		if (gameid != LauncherConfigInfo.preLauncherGameId) {
			// 如果是在更新,取消更新
			if (LauncherAPI.updating) {
				LauncherSDK.StopUpdate(LauncherAPI.currentGameId)
				var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
				var dir = gameInfo.localPath
				var gameId = gameInfo.gameId
				var appId = gameInfo.appId
				var branchId = gameInfo.branchId
				var cut = LauncherSDK.ChangeToAnotherGameConfig(gameId, dir, appId, branchId)
				LauncherAPI.updating = false
			}

			// 出现任何错误，游戏启动按钮都能正常操作
			if (LauncherSDK.forceStartGameEnable) {
				LauncherAPI.forceStartGame = true
				LauncherAPI.btnStatusChange("startGame")
			}
		}
	}
}