///////////////////////////////////////////////////////
// 描述：项目组需要自定义的模块
//
// 版本：v3.0
// 时间：2024-07
//
///////////////////////////////////////////////////////

var LauncherAPI = {
    "repairStatus": false,
    "currentGameId": "",
    "zoneCode": "",
	"init": function() {
		//LauncherAPI.moveFile()
		APIHandle.setBaseUrl(LauncherConfigInfo.preCdnBaseUrl)
		var div_main_clazz = "moveable"
		var btn_close_id = "btn_close"
        
        LauncherSDK.Init()
		
        LauncherUserCustomFn.Init()

        // 启动moveable样式的拖动
        LauncherSDK.EnableMove(div_main_clazz);

        // 注册关闭按钮的响应函数
        var btnClose = document.getElementById(btn_close_id);
        if (btnClose != null) {
			btnClose.onclick = function () { 
                LauncherSDK.Close();
            }
        }

        LauncherSDK.ChangeToAnotherGameConfig(LauncherSDK.launcherGameId, ".\\", "-1", LauncherSDK.branchId)
		LauncherAPI.currentGameId = LauncherSDK.launcherGameId
        LauncherAPI.zoneCode = APIHandle.getZoneCode(LauncherSDK.launcherGameId, LauncherSDK.branchId)
        var localVerCode = this.getLocalVerCode()
        var serverVerCode = this.getServerLatestVerCode()
        if (serverVerCode != localVerCode) {
            var minVersion = this.getMinVersion()
            if (localVerCode < minVersion) {
                var repairDir = "."
                LauncherAPI.repairStatus = true
                LauncherUserCustomFn.beginPreUpdate(localVerCode, serverVerCode);
                var ret = LauncherSDK.RepairClient(LauncherAPI.currentGameId, repairDir, LauncherAPI.zoneCode);
                return
            }
        }

        setTimeout(function() {
            // -1关闭前置更新，1开启前置更新
            var ret = LauncherUserCustomFn.preUpdateHandle(1)

            if (ret == 0) {
                LauncherSDK.StartGame(LauncherSDK.launcherGameId, "-pre_over")
            }
        }, 2000)

	},
	"versionRender": function () {
		var localVerCode = this.getLocalVerCode()
		var serverVerCode = this.getServerLatestVerCode()
		$("#LocalVersion").text("当前版本：" + localVerCode);
		$("#newVersion").text("需要更新版本：" + serverVerCode);
	},
	"getLocalVerCode": function (code) {
		var localVersion = LauncherSDK.GetLocalCurVer(LauncherSDK.launcherGameId, LauncherSDK.launcherUpdateCode)
		return localVersion.split('.')[3] * 1
	},
	"getServerLatestVerCode": function (code) {
		//var version = LauncherSDK.GetServerLatestVer(LauncherSDK.launcherId, LauncherSDK.launcherUpdateCode, "0")
        var version = APIHandle.getRemoteVersion(LauncherSDK.launcherGameId, "-1", LauncherSDK.branchId,"-1")
        version = version.must
		return version.split('.')[3] * 1
	},
	"getMinVersion": function (code) {
		if (!code) {
			code = LauncherAPI.zoneCode
		}
		var version = APIHandle.getRemoteVersion(LauncherSDK.launcherGameId, "-1", LauncherSDK.branchId,"-1").min
		return version.split('.')[3] * 1
	}
}


var LauncherUserCustomFn = {
    "Init": function() {
        LauncherSDK.launcherGameId = LauncherConfigInfo.preLauncherGameId
        LauncherSDK.launcherId = LauncherConfigInfo.preLauncherId;
        LauncherSDK.branchId = LauncherConfigInfo.preBranchId;
        LauncherSDK.launcherUpdateCode = LauncherConfigInfo.preLauncherUpdateCode;
	},
    // Launcher启动器更新 -1关闭前置更新，1开启前置更新
    "preUpdateHandle": function(type) {
		if (type == 1) {
			// 开始检测
			var intLocalVerCode = LauncherAPI.getLocalVerCode()
			var intServerVerCode = LauncherAPI.getServerLatestVerCode()
			var updateFlag = intServerVerCode > intLocalVerCode || intLocalVerCode > intServerVerCode

			if (updateFlag && !LauncherSDK.launcherUpdating) { //最新大于本地，且未开始更新才更新
				LauncherSDK.launcherUpdating = true
				var bRet = LauncherSDK.StartUpdate(LauncherSDK.launcherGameId, "0", LauncherSDK.launcherUpdateCode)

				if (bRet > 0) { //需要更新
					LauncherUserCustomFn.beginPreUpdate(intLocalVerCode, intServerVerCode)
					return 1
				} else { //无需更新，或出错
					LauncherSDK.launcherUpdating = false
				}
			} else if (intServerVerCode <= intLocalVerCode) { //最新小于等于本地，无需更新

			} else { //已开始更新，或出错

			}
		} else if (type == 2) {
			LauncherSDK.launcherUpdating = false
			LauncherUserCustomFn.endPreUpdate()
		}
		return 0
	},
    /**
     * 更新速度
     * @param {*} gameid 
     * @param {*} strDownloadSpeed 
     */
    "UpdateDownloadSpeed": function(gameid,strDownloadSpeed) {

    },
    /**
     * 剩余时间
     */
    "UpdateDownloadRemainingTime": function() {
        $("#download_remaining_time").html("剩余时间：" + strDownloadRemainingTime);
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
		}
        if(progress > 0) {
            this.showExtendInfo(progress)
        }
    },
    /**
     * 更新下载 消息文案
     * @param {*} gameid 
     * @param {*} info 
     */
    "SetInfo": function(gameid, info) {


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
        if (LauncherSDK.launcherUpdating) {
            LauncherUserCustomFn.preUpdateHandle(2)
            return
        }
        if (LauncherAPI.repairStatus) {
			LauncherAPI.repairStatus = false
            LauncherSDK.StartGame(LauncherSDK.launcherGameId, "-pre_over")
            return
		}
        LauncherAPI.versionRender()
    },
    /**
     * 开始Launcher更新逻辑
     */
    "beginPreUpdate": function(localVerCode, serverVerCode) {
		var ctrlBody = window.document.getElementById("main_body")
        if (ctrlBody != null) {
            ctrlBody.style.backgroundImage = "url(image/loading_2.png)";
        }
        var ctrlBtnClose = window.document.getElementById("btn_close");
        if (ctrlBtnClose != null) {
            ctrlBtnClose.style.display = "block";
        }

        var ctrlProgressNum = window.document.getElementById("ProgressNum");
        if (ctrlProgressNum != null) {
            ctrlProgressNum.style.display = "block";
        }
        setTimeout(function() {
            LauncherSDK.UpdateWindow()
        }, 100);
    },
    /**
     * Launcher更新结束逻辑
     */
    "endPreUpdate": function() {
        // 完成前置更新下载
		LauncherSDK.StartGame(LauncherSDK.launcherGameId, "-pre_over")
    },
    "showExtendInfo": function(progress) {
        var ctrlProgress = document.getElementById("div_progress_all");
        if (ctrlProgress != null) {
            ctrlProgress.style.width = progress + "%";
        }
    },
    /**
     *  显示错误弹窗
     * @param message
     */
    "showErrorDialog": function (message) {
        //$("#dialog_message").text(message);
        var loading = window.document.getElementById("loading")
        loading.style.display = "none";

        var dialog = window.document.getElementById("error_dialog")
        dialog.style.display = "block";
    },
    /**
     * (完整性修复)更新单个文件进度
     */
    "RepairSingleProgress": function(progress) {
        //$("#repair_single_progress").html("更新单个文件进度：" + progress);
    },
    /**
     * (完整性修复)更新总进度
     */
    "RepairTotalProgress": function(progress, isDownload) {
        //$("#repair_total_progress").html("更新总进度：" + progress);
        LauncherUserCustomFn.showExtendInfo(progress)
    },
    /**
     * (完整性修复)更新当前正在处理的文件名
     */
    "RepairCurFileName": function(curFileName) {
        //$("#repair_cur_file_name").html("正在处理：" + curFileName);
    },
    /**
     * 找不到补丁包，需要修复客户端
     */
    "NeedRepairClient": function() {
        LauncherSDK.RepairClient(LauncherAPI.currentGameId, ".", LauncherAPI.zoneCode)
    }
}