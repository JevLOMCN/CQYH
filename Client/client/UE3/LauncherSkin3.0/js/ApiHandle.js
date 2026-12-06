var api_handle_base_url = ""

var cdn_handle_base_url = LauncherConfigInfo.cdnBaseUrl;
var pre_cdn_handle_base_url = LauncherConfigInfo.preCdnBaseUrl;

var ver2_dat_url = cdn_handle_base_url + LauncherConfigInfo.gameVer2DatUrl;

var cache_list = {
    "gameList": 0,
    "server": 0,
    "ver2": 0
}

// 游戏列表
var game_list = []
// 游戏列表， key:appId-branchId
var game_map = {}

var LauncherGameInfo = {}

// 区服列表
var server_list = []
// 游戏启动参数，key:appId_branchId_areaId_subId
var game_meta_params = {}

var serverListMD5 = ""

var APIHANDLE_ENABLE_CDNAUTH = false



jQuery.support.cors = true;
var APIHandle = {
    "token": '',
    "setEnableCDNAuth": function(bol) {
        APIHANDLE_ENABLE_CDNAUTH = bol
    },
    "setBaseUrl": function(url) {
        cdn_handle_base_url = url
    },
    "setVer2DatUrl": function(ver2DatPath) {
        ver2_dat_url = cdn_handle_base_url + ver2DatPath
    },
    "renderVersion": function(version) {
        try {
            LauncherUserCustomFn.renderVersion(version)
        } catch(e) {
        }
    },
    // 渲染游戏列表
    "rendererGameList": function(){
        
    },
    "getAreaStatusClass": function(statusCode) {
        var statusDotClass = 'legend_dot_smooth';
        // statusCode: 5=空闲, 6=火爆, 7=预注册, 4=维护中
        if (statusCode == 5) {
            statusDotClass = 'legend_dot_smooth';
        } else if (statusCode == 6) {
            statusDotClass = 'legend_dot_hot';
        }else if (statusCode == 7) {
            statusDotClass = 'legend_dot_preregister';
        } else if (statusCode == 4) {
            statusDotClass = 'legend_dot_maintenance';
        }
        return statusDotClass
    },
    // 渲染区服列表
    "rendererServerList": function(launcherId, branchId, appId){
        // 保存当前参数，供区域切换时使用
        window.currentLauncherId = launcherId;
        window.currentBranchId = branchId;
        window.currentAppId = appId;
        
        var tmpServerList = server_list
        var areaArr = []

        function addArray(subAreaList, areaId, areaId2, parentName) {
            for(var j=0; j<subAreaList.length; j++) {
                var subItem = subAreaList[j]
                var subId = subItem.id
                
                var subName = subItem.serverName
                var tmp_meta = subItem.meta
                var tmp_id = appId + "_" + branchId + "_" + areaId2 + "_" + subId
                var mapAreaId = subItem.mapAreaId || areaId2
                var mapGroupId = subItem.mapGroupId || subId
                var tmp_map_id = appId + "_" + branchId + "_" + mapAreaId + "_" + mapGroupId
                var newMeta = {}
                newMeta.originMeta = tmp_meta
                newMeta.areaid = areaId2
                newMeta.groupid = subId
                newMeta.mapAreaid = mapAreaId
                newMeta.mapGroupid = mapGroupId
                newMeta.groupname = subName
                newMeta.address = subItem.domain
                game_meta_params[tmp_id] = newMeta

                var statusCode = subItem.statusCode
                var level_2_areaId = areaId2
                var level_3_areaId = subItem.id

                var tmp_json = {
                    "id": tmp_id,
                    "mpId": tmp_map_id,
                    "launcherId" : launcherId,
                    "branchId" : branchId,
                    "appId" : appId,
                    "areaId": areaId,
                    "area2Id": level_2_areaId,
                    "area3Id": level_3_areaId,
                    "subId" :subId,
                    "name": parentName + subName,
                    "areastatus": statusCode,
                    "areastatusDesc": subItem.status,
                    "mapAreaId": mapAreaId,
                    "mapGroupId": mapGroupId,
                    "tagName": subItem.tagName
                }
                areaArr.push(tmp_json)
            }
        }

        for(var i=0; i<tmpServerList.length; i++) {
            var item = tmpServerList[i]
            var subAreaList = item.subArea
            var name = item.name
            var areaId = item.id
            for (var j = 0; j < subAreaList.length; j++) {
                var subItem = subAreaList[j]
                var groupInfos = subItem.groupInfos
                var subItemName = subItem.name
                var areaId2 = subItem.id
                if (name != '经典版') {
                    subItemName = ""
                }
                addArray(groupInfos, areaId, areaId2, subItemName)
            }
        }

        var newMd5Str = JSON.stringify(areaArr)
        newMd5Str = CryptoJS.MD5(newMd5Str).toString()
        if (newMd5Str == serverListMD5) {
            // 如果数据没有变化，只切换显示区域
            // if (server_list.length > 0) {
            //     APIHandle.showServerListByArea(server_list[0].id);
            // }
            return;
        }
        serverListMD5 = newMd5Str

        // 先销毁滚动条实例，避免清空DOM后实例失效
        if (typeof $.fn.mCustomScrollbar !== 'undefined') {
            try {
                var areaSlist = $('#areaSlist');
                if (areaSlist.data('mCS')) {
                    areaSlist.mCustomScrollbar('destroy');
                }
                var areaSlistRecommend = $('#areaSlist_recommend');
                if (areaSlistRecommend.data('mCS')) {
                    areaSlistRecommend.mCustomScrollbar('destroy');
                }
            } catch(e) {
                // 忽略销毁错误
            }
        }

        // 渲染左侧区域分类导航菜单
        var serverNavList = $('#serverNavList');
        serverNavList.html('');
        var navHtml = '';
        for(var i=0; i<tmpServerList.length; i++) {
            var areaItem = tmpServerList[i]
            var areaId = areaItem.id
            var areaName = areaItem.name
            var navClass = i === 0 ? 'server_nav_item server_nav_item_active' : 'server_nav_item';
            navHtml += '<div id="level_1_' + areaId + '" class="no_move ' + navClass + '" data-area-id="' + areaId + '">' + areaName + '</div>';
        }
        serverNavList.html(navHtml);
        
        // 一次性渲染所有服务器到HTML，按分类分组显示
        var areaSlist = $('#areaSlist');
        areaSlist.html('');

        var newHtml = '';
        var ahtml = '';
        
        // 按区域分组服务器
        var serverGroups = {};
        for(var i=0; i<areaArr.length; i++){
            var server = areaArr[i];
            var areaId = server.areaId;
            if (!serverGroups[areaId]) {
                serverGroups[areaId] = [];
            }
            serverGroups[areaId].push(server);
        }
        
        // 按server_list的顺序生成HTML
        for(var i=0; i<tmpServerList.length; i++){
            var areaItem = tmpServerList[i];
            var areaId = areaItem.id;
            var areaName = areaItem.name;
            var servers = serverGroups[areaId] || [];
            
            if (servers.length > 0) {
                // 添加分类标题
                ahtml += '<div class="server_list_grid_title" data-area-id="' + areaId + '" point-area-id="' + areaId + '">'
                      + '<span class="server_list_grid_title_line server_list_grid_title_line_l"></span>'
                      + '<span class="server_list_grid_title_txt no_move">' + areaName + '</span>'
                      + '<span class="server_list_grid_title_line server_list_grid_title_line_r"></span>'
                      + '</div>';
                // 添加服务器列表容器
                ahtml += '<div class="server_list_grid_items no_move">';
                
                // 生成该分类下的所有服务器
                for(var j=0; j<servers.length; j++){
                    var server = servers[j];
                    var appendAttr = "";
                    for (var key in server) {
                        appendAttr += ' ' + key + '="' + server[key] + '"'
                    }
                    var parentId = "level_1_" + server['areaId']
                    appendAttr += ' ' + 'ParentId="' + parentId + '"'
                    var statusCode = server.areastatus || 1;
                    var statusDotClass = APIHandle.getAreaStatusClass(statusCode);
                    // 生成服务器项HTML
                    var tmplateServerItem = ''
                    tmplateServerItem += '<div ' + appendAttr + ' class="server_item no_move" id="'+server.id+'" data-area-id="'+server.areaId+'" dataId="'+server.subId+'" dataname="'+server.name+'" areastatus="'+statusCode+'">';
                        tmplateServerItem += '<div class="server_item_tag_1"></div>';
                        tmplateServerItem += '<div class="no_move">';
                            tmplateServerItem += '<div class="server_name no_move">'+server.name+'</div>';
                            tmplateServerItem += '<div class="server_status_txt no_move">';
                            tmplateServerItem += '<div class="server_status_line">|</div>';
                            tmplateServerItem += '<div class="server_status_dot no_move ' + statusDotClass + '"  style="float: left;"></div>';
                            tmplateServerItem += '<div class="no_move">'+server.areastatusDesc+'</div>';
                        tmplateServerItem += '</div>';
                        tmplateServerItem += '</div>';
                    tmplateServerItem += '</div>';

                    ahtml += tmplateServerItem;
                    if (server.tagName == '推荐服') {
                        newHtml += tmplateServerItem.replace("server_item_tag_1", "server_item_tag").replace(server.id, 'new_' + server.id);
                    }
                }
                ahtml += '</div>';
            }
        }
        
        areaSlist.html(ahtml);

        $("#areaSlist_recommend").html(newHtml);
        
        // 初始化自定义滚动条
        APIHandle.initCustomScrollbar();

    },
    // 初始化自定义滚动条
    "initCustomScrollbar": function(){
        if (LauncherSDK.GetIEVersion() < 9) {
            return;
        }
        try {
            // 为服务器列表容器初始化自定义滚动条
            if (typeof $.fn.mCustomScrollbar !== 'undefined') {
                var areaSlist = $('#areaSlist');
                if (areaSlist.length > 0) {
                    // 先销毁已存在的滚动条实例，避免重复初始化
                    if (areaSlist.data('mCS')) {
                        try {
                            areaSlist.mCustomScrollbar('destroy');
                        } catch(e) {
                            // 忽略销毁错误
                        }
                    }
                    areaSlist.mCustomScrollbar({
                        theme: "my-theme",
                        scrollbarPosition: 'inside',
                        scrollInertia: 0
                    });
                }
                
                // 为推荐服务器列表初始化自定义滚动条（如果存在）
                var areaSlistRecommend = $('#areaSlist_recommend');
                if (areaSlistRecommend.length > 0) {
                    // 先销毁已存在的滚动条实例，避免重复初始化
                    if (areaSlistRecommend.data('mCS')) {
                        try {
                            areaSlistRecommend.mCustomScrollbar('destroy');
                        } catch(e) {
                            // 忽略销毁错误
                        }
                    }
                    // 延迟初始化，确保DOM已完全渲染
                    areaSlistRecommend.mCustomScrollbar({
                        theme: "my-theme",
                        scrollbarPosition: 'inside',
                        scrollInertia: 0
                    });
                }
            }
        } catch(e) {
            // 如果初始化失败，忽略错误
        }
    },
    // 更新自定义滚动条（内容变化后调用）
    "updateCustomScrollbar": function(){
        try {
            if (typeof $.fn.mCustomScrollbar !== 'undefined') {
                var areaSlist = $('#areaSlist');
                if (areaSlist.length > 0 && areaSlist.data('mCS')) {
                    areaSlist.mCustomScrollbar("update");
                }
                
                var areaSlistRecommend = $('#areaSlist_recommend');
                if (areaSlistRecommend.length > 0 && areaSlistRecommend.data('mCS')) {
                    areaSlistRecommend.mCustomScrollbar("update");
                }
            }
        } catch(e) {
            // 如果更新失败，忽略错误
        }
    },
    // 根据区域ID滚动定位到对应的服务器分类
    "showServerListByArea": function(areaId){
        var areaSlist = $('#areaSlist');
        // 查找对应区域的标题元素
        var targetTitle = areaSlist.find('.server_list_grid_title[point-area-id="' + areaId + '"]');
        if (targetTitle.length > 0) {
            // 延迟执行，确保DOM已渲染
            setTimeout(function() {
                try {
                    // 使用 position() 获取相对于父容器的位置，而不是 offset() 相对于文档的位置
                    var targetPosition = targetTitle.position();
                    var scrollTo = targetPosition.top + areaSlist.scrollTop() - 20;
                    
                    // 确保 scrollTo 不为负数
                    if (scrollTo < 0) {
                        scrollTo = 0;
                    }
                    
                    if (typeof $.fn.mCustomScrollbar !== 'undefined' && areaSlist.data('mCS')) {
                        // 使用自定义滚动条滚动
                        areaSlist.mCustomScrollbar("scrollTo", scrollTo, {
                            scrollInertia: 200
                        });
                    } else {
                        // 使用原生滚动
                        areaSlist.animate({
                            scrollTop: scrollTo
                        }, 200);
                    }
                } catch(e) {
                    // 如果滚动失败，使用简单方式
                    try {
                        var targetPosition = targetTitle.position();
                        var scrollTo = targetPosition.top + areaSlist.scrollTop() - 20;
                        if (scrollTo < 0) {
                            scrollTo = 0;
                        }
                        areaSlist.scrollTop(scrollTo);
                    } catch(e2) {
                        // 最后的降级方案：直接滚动到顶部
                        areaSlist.scrollTop(0);
                    }
                }
            }, 50);
        }
    },
    "logout": function() {
        var path = "/logout"
        var requestInfo = {
            "path": path
        }
        requestInfo.success = function(resp) {
        }
        API_HANDLE_GET(requestInfo);
    },
    "getGameList": function(launcherId) {

        var requestInfo = {}

        requestInfo.success = function(resp) {
            // 重组
            var tmp_gameList = [
                //{"gameId": "游戏唯一id", "gameIco": "图标", "gameName": "123123", "branchId": "分支id","branchName": "分支名", "gameExe": "bin32\\sdo\\SdoAuth.exe"}
            ]
            var gameInfos = resp.gameInfos || resp.data.gameInfos
            for (var i=0; i<gameInfos.length; i++) {
                var item = gameInfos[i]
                var appId = item.appId
                var gameName = item.appName

                var branchInfos = item.branchInfos
                for (var j=0; j<branchInfos.length; j++) {
                    var branch = branchInfos[j]
                    var branchId = branch.branchId
                    var branchName = branch.branchName

                    var buildInfo = branch.buildInfo
                    var gameExe = ""
                    var gameId = APIHandle.getGameId(appId, branchId)
                    var localPath = gameId
                    if (buildInfo) {
                        gameExe = buildInfo.gameExe
                        if (buildInfo.localPath) {
                            localPath = buildInfo.localPath
                        }
                    }

                    var tmp_data = {"appId": appId, "gameId": gameId, "gameIco": "图标", "gameName": gameName, "branchId": branchId,"branchName": branchName, "gameExe": gameExe}
                    tmp_data.localPath = "Game"
                    tmp_data.zoneCode = APIHandle.getZoneCode(appId, branchId)
                    tmp_gameList.push(tmp_data)
                    game_map[gameId] = tmp_data
                    
                }
            }
            game_list = tmp_gameList
            LauncherGameInfo = game_map
            APIHandle.rendererGameList()
        }

        APIHandle.getGameListCDN(launcherId, requestInfo.success)

    },
    "getServerList": function(launcherId, appId, branchId) {
        APIHandle.getServerListCDN(launcherId, appId, branchId, null)
    },
    "getRemoteVersion": function(launcherId, appId, branchId, areaId) {
        var version = APIHandle.getRemoteVersionBackCDN(launcherId, appId, branchId, areaId)
        APIHandle.renderVersion(version)
        return version
    },
    "getGameListCDN": function(launcherId, successFn) {
        var backFullPath = pre_cdn_handle_base_url + "/game/" + launcherId + "/gameList.json"
        var savePath = "LauncherSkin3.0/js/cache/" + launcherId + "/gameList.json"
        var cdnRequestInfo = {
            "path": backFullPath,
            "params": {},
            "apiType": 2,
            "notEncryption": 1
        }
        cdnRequestInfo.success = successFn
        cdnRequestInfo.error = function() {
            var localData = LauncherSDK.ReadFromFile(LauncherConfigInfo.preLauncherGameId, savePath, "utf8")
            if (localData) {
                localData = $.parseJSON(localData)
                successFn(localData) 
            } else {
                var tmp_data = {
                    "appId": LauncherSDK.gameAppId, "gameId": LauncherSDK.gameLauncherId, "gameIco": "图标", "gameName": LauncherSDK.gameAppId, 
                    "branchId": LauncherSDK.gameBranchId,
                    "branchName": LauncherSDK.gameBranchId, "gameExe": ""
                }
                tmp_data.localPath = "game"
                tmp_data.zoneCode = APIHandle.getZoneCode(LauncherSDK.gameAppId, LauncherSDK.gameLauncherId)
                var gameId = APIHandle.getGameId(LauncherSDK.gameAppId, LauncherSDK.gameLauncherId)
                game_map[gameId] = tmp_data
            }
        }
        API_HANDLE_GET(cdnRequestInfo);

        if (!cache_list["gameList"]) {
            cache_list["gameList"] = 1
            setTimeout(function() {
                LauncherSDK.DownloadToFile(backFullPath, savePath)
            }, 0);
        }
    },
    "getServerListCDN": function(launcherId, appId, branchId, successFn) {
        var savePath = "LauncherSkin3.0/js/cache/" + branchId + "/server.json"
        var tmp_root_url = cdn_handle_base_url
        if (APIHANDLE_ENABLE_CDNAUTH) {
            tmp_root_url = LauncherConfigInfo.gameCdnBaseUrl
        }
        var backFullPath = tmp_root_url + "/server/" + appId + "/" + branchId + "/server.json"
        var cdnRequestInfo = {
            "path": backFullPath,
            "params": {},
            "apiType": 2
        }

        cdnRequestInfo.success = function(resp) {
            var areaInfos = resp.areaInfos || resp.data.areaInfos
            server_list = areaInfos
            APIHandle.rendererServerList(launcherId, branchId, appId)
            
        }
        cdnRequestInfo.error = function() {
            var localData = LauncherSDK.ReadFromFile(LauncherConfigInfo.preLauncherGameId, savePath, "utf8")
            if (localData) {
                localData = $.parseJSON(localData)
                cdnRequestInfo.success(localData)
            } else {
                server_list = []
                APIHandle.rendererServerList(launcherId, branchId, appId)
            }
        }
        API_HANDLE_GET(cdnRequestInfo);
        API_HANDLE_ENCRYPTION_DOWNLOAD("server", backFullPath, savePath)
    },
    "getRemoteVersionBackCDN": function(launcherId, appId, branchId, areaId) {
        var savePath = "LauncherSkin3.0/js/cache/" + branchId + "/ver2.dat"
        var version = {
            "must": "0.0.0.0",
            "max": "0.0.0.0",
            "min": "0.0.0.0",
            "view": "0.0.0.0",
            "back": "0.0.0.0"
        }

        var tmp_root_url = cdn_handle_base_url
        if (APIHANDLE_ENABLE_CDNAUTH) {
            tmp_root_url = LauncherConfigInfo.gameCdnBaseUrl
        }

        // 启动器版本
        var backFullPath = tmp_root_url + "/build/ver2data/" + launcherId + "/" + branchId + "/-1/ver2.dat"
        if (appId != "-1") {
            // 游戏版本
            backFullPath = tmp_root_url + "/build/ver2data/" + appId + "/" + branchId + "/-1/ver2.dat"
        }
        
        var cdnRequestInfo = {
            "path": backFullPath,
            "params": {},
            "apiType": 2
        }

        cdnRequestInfo.success = function(resp) {
            var areas = resp.areas
            if (areas.length == 1 || areaId == "-1") {
                version = areas[0]
            } else {
                var tmpAllAreaObj = {}
                for(var i=0; i<areas.length; i++) {
                    var tmpAreaId = areas[i].id
                    
                    if (tmpAreaId == '0') {
                        tmpAllAreaObj = areas[i]
                    }
                    if (areaId == tmpAreaId) {
                        
                        var must = areas[i].must
                        var min = areas[i].min
                        var view = areas[i].view
                        var back = areas[i].back
                        var max = areas[i].max
                        if (must) {
                            version.must = must
                        }
                        if (min) {
                            version.min = min
                        }
                        if (view) {
                            version.view = view
                        } else {
                            version.view = version.must
                        }
                        if (back) {
                            version.back = back
                        }
                        if (max) {
                            version.max = max
                        }
                        break;
                    }
                }
                // 如果没有匹配上，则使用 id 为 0 的
                if (version.must == "0.0.0.0") {
                    version = tmpAllAreaObj
                }
            }
            var packages = resp.packages
            if (packages && packages.length > 0) {
                for(var i=0; i<packages.length; i++) {
                    var item = packages[i]
                    if (item.to == version.must) {
                        if (item.versionView) {
                            version.view = item.versionView
                        }
                        break
                    }
                }
            }
        }
        cdnRequestInfo.error = function() {
            var localData = LauncherSDK.ReadFromFile(LauncherConfigInfo.preLauncherGameId, savePath, "utf8")
            if (localData) {
                localData = $.parseJSON(localData)
                cdnRequestInfo.success(localData)
            } else {
                var tmpView = $("#newVersion").text() || "---"
                var versionJson = {
                    "must": "0.0.0.1",
                    "max": "0.0.0.1",
                    "min": "0.0.0.0",
                    "view": tmpView,
                    "back": "0.0.0.0"
                }
                version = versionJson
            }
        }
        API_HANDLE_GET(cdnRequestInfo);

        API_HANDLE_ENCRYPTION_DOWNLOAD("ver2", backFullPath, savePath)
        return version
    },
    "getGameId": function(appId, branchId) {
        return appId + "_" + branchId + "_v3"
    },
    "getZoneCode": function(appId, branchId) {
        return "zone" + appId + "_" + branchId + "_v3"
    },
    "startBackDownload": function() {
        LauncherSDK.StartBackDownload(globalGameId, "0", LauncherAPI.zoneCode)
    },
    "getBackSize": function() {
        try {
            var must = $("#mustVersionVal").html()
            var back = $("#backVersionVal").html()
            var requestInfo = {
                "path": ver2_dat_url,
                "apiType": 2
            }
            requestInfo.success = function(resp) {
                var data = resp
                var baseUrl = data.baseUrl
                var packages = data.packages
                var fileListUrl = ""
                for (var key in packages) {
                    var item = packages[key]
                    var from = item.from
                    var to = item.to
                    if (from == must && to == back) {
                        fileListUrl = item.fileListUrl
                        break
                    }
                }
                if (fileListUrl) {
                    var requestInfo2 = {
                        "path": baseUrl + fileListUrl,
                        "apiType": 2,
                        "backSizeAuth": 1
                    }
                    requestInfo2.success = function(resp) {
                        var data2 = resp
                        var fileList = data2.fileList
                        var sumSize = 0
                        for (var key in fileList) {
                            var item = fileList[key]
                            // 转成MB
                            var size = item.size / 1024 / 1024
                            sumSize += size * 1
                        }

                        $("#backSizeVal").html(bytesToSize(sumSize))
                    }
                    API_HANDLE_GET(requestInfo2);
                }
            }
            API_HANDLE_GET(requestInfo);
        }catch(e) {
            $("#backSizeVal").html("[Failed to retrieve]")
        }
    }
}

var units = ['MB', 'GB', 'TB', 'PB', 'EB', 'ZB', 'YB'];
function bytesToSize(bytes) {
    var i = 0;
    while (bytes >= 1024) {
        bytes /= 1024;
        i++;
    }
    return (bytes).toFixed(2) + ' ' + units[i]; // 保留两位小数
}

function API_HANDLE_ENCRYPTION_DOWNLOAD(key, path, savePath) {

    if (!cache_list[key]) {
        cache_list[key] = 1

        setTimeout(function() {
            if (APIHANDLE_ENABLE_CDNAUTH) {
                try {
                    var authInfo = LauncherSDK.GetAuthInfo(LauncherConfigInfo.gameAppId, path)
                    authInfo = JSON.parse(authInfo)
                    path = authInfo.authUrl
                } catch (e) {
                }
            }
            LauncherSDK.DownloadToFile(path, savePath)
        }, 0);
    }
}

function API_HANDLE_UPDATE_STATUS(statusCode) {
    setTimeout(function(){
        if (apiHandle_EnableCdnAuth) {
            try {
                LauncherSDK.UpdateAuthCode(statusCode)
            } catch (e) {
            }
        }
    }, 1);
}

function API_HANDLE_GET(info) {
	var path = info.path
	var params = info.params
	var successFn = info.success
	var errorFn = info.error
    // apiType=1 正常接口，apiType=2 CDN接口
    var apiType = info.apiType || 1
    
	if (!params) {
		params = {}
	}
    var fullPath = path
    params.time = new Date().getTime();

    var requestInfo = {
		url: fullPath,
		type: 'GET',
		data: params,
        async: false, //接口都为同步
		success: function(response, status) {
            try {
                response = JSON.parse(response);
            } catch (e) {
            }
            if (apiType == 2) {
                // 请求成功时的回调函数
                successFn(response)
                return
            }
            var resultCode = response.resultCode
            if (resultCode == "0") {
                // 请求成功时的回调函数
                successFn(response.data)
            }
		},
		error: function(xhr, status, error) {
            if (errorFn) {
                // 请求失败时的回调函数
                errorFn()
            }
            //API_HANDLE_UPDATE_STATUS(xhr.status)
		}
	}

    API_HANDLE_CLIENT_GET(info, requestInfo)

    //API_HANDLE_BROWSER_GET(info, requestInfo)
}

/**
 * 浏览器发起请求
 * @param {*} info 入参
 * @param {*} requestInfo ajax请求参数 
 */
function API_HANDLE_BROWSER_GET(info, requestInfo) {
    var backSizeAuth = info.backSizeAuth || 0
    var fullPath = requestInfo.url
    if (backSizeAuth || (APIHANDLE_ENABLE_CDNAUTH && !info.notEncryption)) {
        try {
            var authInfo = LauncherSDK.GetAuthInfo(LauncherConfigInfo.gameAppId, fullPath)
            authInfo = $.parseJSON(authInfo)

            var authUrl = authInfo.authUrl
            var UA = authInfo.UA
            var referer = authInfo.referer

            fullPath = authUrl
            requestInfo.url = fullPath

            requestInfo.headers = {
                'UA': UA,
                "referer": referer
            }
        } catch (e) {

        }
    }
	$.ajax(requestInfo);
}

/**
 * 客户端发起请求
 * @param {*} info 入参
 * @param {*} requestInfo ajax请求参数 
 */
 function API_HANDLE_CLIENT_GET(info, requestInfo) {

    var nGetURLType = 1
    var backSizeAuth = info.backSizeAuth || 0
    var fullPath = requestInfo.url
    var successFn = info.success
	var errorFn = info.error
    // apiType=1 正常接口，apiType=2 CDN接口
    var apiType = info.apiType || 1
    if (backSizeAuth || (APIHANDLE_ENABLE_CDNAUTH && !info.notEncryption)) {
        nGetURLType = 2
    }
    fullPath = fullPath + (fullPath.indexOf('?') === -1 ? '?' : '&') + toQueryString(requestInfo.data);
    var ret = LauncherSDK.GetURL(fullPath, "utf-8", nGetURLType)
    
    if (ret) {
        try {
            ret = JSON.parse(ret);
        } catch (e) {
            errorFn()
            return
        }
        if (apiType == 2) {
            // 请求成功时的回调函数
            successFn(ret)
            return
        }
        var resultCode = ret.resultCode
        if (resultCode == "0") {
            // 请求成功时的回调函数
            successFn(ret.data)
        }
    } else {
        errorFn()
    }
}

// 将对象转换为查询字符串
function toQueryString(obj) {
    var parts = [];
    for (var key in obj) {
        if (obj.hasOwnProperty(key)) {
            parts.push(encodeURIComponent(key) + '=' + encodeURIComponent(obj[key]));
        }
    }
    return parts.join('&');
}
