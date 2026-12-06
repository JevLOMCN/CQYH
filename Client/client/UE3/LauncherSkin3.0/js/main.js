window.repairStatus = false


var mainObj = {
  "currName": "",
  "currId": "",
  "currAreaStatus": 1
}

$(document).ready(function () {
  var hasBackDownLoad = false
  // 24-10-11====================================================================
  // 常态启动定时刷新器：定时检查大区维护状态
  loopBtnChange()

  // 点击设置按钮
  $("body,html").on("click", function() {
    $(".mask_setting_operate").hide()
  });
  $(".btn_setting").click(function(o) {
    o.stopPropagation();
    $(".mask_setting_operate").show();
    
  });

  //测试点击设置按钮，实际自行判断============
  $(".mask_setting_ul a").click(function(o) {
    o.stopPropagation();
    var idname = $(this).attr("id");
    if(idname=='btn_sever_setting'){
      // System Settings
      $('.mask_sever').addClass('act');
      LauncherAPI.openSetting()
      //LauncherSDK.UpdateWindow()
    }
    if(idname=='btn_patch_setting'){
      // Pre-download
      $('.mask_patch').addClass('act');
      $(".patch_line_box").hide()

      if (LauncherAPI.backDownloadStatus == "0") {
        hasBackDownLoad = LauncherAPI.hasBackDownload()
        if (hasBackDownLoad) {
          APIHandle.getBackSize()
          $("#sp_has_num").text($("#backSizeVal").text())
          $(".has_patch_cls").show()
        } else {
          $(".no_patch_cls").show()
        }
      } else {
        $(".down_patch_cls").show()
      }

    }
    if(idname=='btn_repair_setting'){
      if (LauncherAPI.updating) {
        alert("Cannot repair the client while a version update is in progress. Please try again when it has finished.")
        return;
      }
      $("#repair_type").text("")
      $("#patch_progress_num").text("Total progress: 0%")
      $("#patch_progress_line").css("width",  "0%")
      $("#download_repair").html("");
      $(".repair_btn").hide()
			$(".repair_btn").eq(0).show()
      // Repair Client
      $('.mask_repair').addClass('act');
      $(".down_repair_cls").hide()
      $(".has_repair_cls").show()
    }
    $(".mask_setting_operate").hide();
  });
  //测试点击设置按钮，实际自行判断============
  // 关闭设置类弹窗
  $('.mask_close').on("click", function(event) {

    if (window.repairStatus) {

      var ret = confirm("Closing this window will stop the repair, and it will have to start over next time. Continue?")
      if (ret) {
        $(".repair_line_box").hide()
        $(".patch_line_box").hide()
        $('.maskcls').removeClass('act');
    
        // 完整性修复按钮重置
        $(".repair_btn").hide()
        $(".repair_btn").eq(0).show()
        window.repairStatus = false
        LauncherSDK.CancelRepairClient();
      } else {
        event.stopPropagation();
        return
      }

    } else {

      $(".repair_line_box").hide()
      $(".patch_line_box").hide()
      $('.maskcls').removeClass('act');
  
      // 完整性修复按钮重置
      $(".repair_btn").hide()
      $(".repair_btn").eq(0).show()
    }
      
  });

  // Start repair
  $('#has_repair_down').click(function() {
    if (LauncherAPI.currentGameId) {
      var serverVerCode = LauncherAPI.getServerLatestVerCode()
      if (serverVerCode <= 0) {
        alert("Coming soon. Please check the latest official announcements.")
        return
      }

      var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
      if (gameInfo) {
		LauncherAPI.forceClose()
        var repairDir = ".\\" + gameInfo.localPath;
        window.repairStatus = true
        var ret = LauncherSDK.RepairClient(LauncherAPI.currentGameId, repairDir, LauncherAPI.zoneCode);
        $(".repair_line_box").hide()
        $(".down_repair_cls").show()
      } else {
        alert("Game not found")
      }
    } else {
      alert("Please select a game")
    }
  });

  // Not now
  $('#has_repair_no').click(function() {
    $('.maskcls').removeClass('act');
  });

  $('.repair_btn_complete').on("click", function(e) {
    e.stopPropagation()
    window.repairStatus = false
    $(".repair_line_box").hide()
    $(".patch_line_box").hide()
    $('.maskcls').removeClass('act');

    // 完整性修复按钮重置
    $(".repair_btn").hide()
    $(".repair_btn").eq(0).show()
    LauncherAPI.newVersionRender()
  });

  //选择关闭面板操作
  $('.ck_box').click(function() {
    $('.ck_box').removeClass('act');
    $(this).addClass('act');
  });

  //选择关闭面板操作
  $('.ck64_box').click(function() {
    if (LauncherAPI.exe64Enable) {
      $(this).removeClass('act');
    } else {
      $(this).addClass('act');
    }
    LauncherAPI.exe64Enable = !LauncherAPI.exe64Enable
    LauncherSDK.SetFileCookie(LauncherAPI.cacheExe64Key, LauncherAPI.exe64Enable ? "1" : "0")
  });

  $(".dk_box").click(function() {
    $('.dk_box').removeClass('act');
    $(this).addClass('act');
  })

  //System Settings保存
  $('#sever_save').click(function() {
    //交互逻辑自行判断
    LauncherAPI.saveSetting()
    alert("Saved successfully")
  });
  //System Settings取消
  $('#sever_close').click(function() {
    $('.maskcls').removeClass('act');
  });

  //没有更新版本按钮
  $('#no_patch_btn').click(function() {
    $('.maskcls').removeClass('act');
  });
  // No, thanks 当前版本
  $('#has_patch_no').click(function() {
    $('.maskcls').removeClass('act');
  });
  //当前版本 Start download
  $('#has_patch_down').click(function() {
    var ret = LauncherAPI.startBackDownload()
    if (ret > 0) {
      $(".patch_line_box").hide()
      $(".down_patch_cls").show()
      $(".back_download_msg").text("Start download")
    } else {
      alert("No pre-download version available")
    }

  });

  $("#btn_account_setting").on('click', function() {
    var userConfirmation = window.confirm("Switch account?");
    if (userConfirmation) {
      LauncherSDK.QuitLogin()
    }
  })

  // 设置里面的 退出
  $("#btn_out_setting").on('click', function() {
    var userConfirmation = window.confirm("Are you sure you want to exit?");
    if (userConfirmation) {
      LauncherSDK.SetTrayMode(0)
      LauncherSDK.Close()
    }
  })
  
  // 后台下载 Pause download
  $("#down_patch_stop").on('click', function() {
    $(".back_down_btn").hide()
    $("#down_patch_stop_disabled").show()
    setTimeout(function(){
      LauncherSDK.StopUpdate(LauncherAPI.currentGameId)
      var gameInfo = LauncherGameInfo[LauncherAPI.currentGameId]
      var dir = gameInfo.localPath
      var gameId = gameInfo.gameId
      var appId = gameInfo.appId
      var branchId = gameInfo.branchId
      var cut = LauncherSDK.ChangeToAnotherGameConfig(gameId, dir, appId, branchId)
      setTimeout(function() {
        $("#down_patch_stop_disabled").hide()
        $("#back_download_msg").text("Download paused")
        $("#down_patch_start").show()
        $("#back_speed").text("");
        $("#bakc_download_remaining_time").text("");
        $("#back_download_size").text("")
      }, 500);
    }, 1000);
    
  })

  // 后台下载 Resume download
  $("#down_patch_start").on('click', function() {
    $(".back_down_btn").hide()
    LauncherAPI.startBackDownload()
    $("#down_patch_stop").show()
  })

  // 后台下载 好的
  $("#down_patch_over").on('click', function() {
    $('.mask_close').click()
  })

  $("#back_version_msg").on('click', function() {
    var obj = $(".phas_box.act")
    if (obj.length <= 0) {
      $(this).addClass('act');
      var backVer = $("#backVersionVal").text()
      LauncherSDK.SetCookie(LauncherAPI.cacheBackMsgKey + backVer, 1, 15)
      $(".setting_tips_icon").hide()
      $(".tips_icon").hide()
    } else {
      $(this).removeClass('act');
      var backVer = $("#backVersionVal").text()
      LauncherSDK.SetCookie(LauncherAPI.cacheBackMsgKey + backVer, 0, 15)
      $(".setting_tips_icon").show()
      $(".tips_icon").show()
    }
  })
  // 24-10-11====================================================================
  
  // 点击服务器项（新结构 - 统一处理推荐列表和普通列表）
  $('#areaSlist, #areaSlist_recommend').on("click",'.server_item',function(){
    mainObj.currId = $(this).attr('id')
    
    if (mainObj.currId.indexOf("new_") !== -1) {
      mainObj.currId = mainObj.currId.replace("new_", "")
    }
    mainObj.currName = $(this).attr('dataname')
    mainObj.currAreaStatus = $(this).attr('areastatus')
    if (mainObj.currId) {
      $(".server_item").removeClass("server_item_active");
      $(this).addClass("server_item_active");
      
      // 激活对应的分类菜单，但不触发滚动定位
      var areaId = $(this).attr('data-area-id');
      if (areaId) {
        // 找到对应的导航菜单项并激活
        $('#serverNavList').find('.server_nav_item[data-area-id="' + areaId + '"]').addClass("server_nav_item_active").siblings().removeClass("server_nav_item_active");
      }
    }
  });
  
  // 点击区域分类导航（切换区域）
  $('#serverNavList').on("click",'.server_nav_item',function(){
    var areaId = $(this).attr('data-area-id');
    $(this).addClass("server_nav_item_active").siblings().removeClass("server_nav_item_active");
    
    // 通过显示/隐藏切换服务器列表
    APIHandle.showServerListByArea(areaId);

  });
  
  var loopBtnChangeTimer = null
  function loopBtnChange() {
    //var randomNum = Math.floor(Math.random() * 30) * 1000;
    var time = 5 * 60 * 1000;
    if (loopBtnChangeTimer) {
      clearInterval(loopBtnChangeTimer)
    }
    loopBtnChangeTimer = setInterval(function() {
      // 自动刷新区服列表，并检查是否解除维护
	  LauncherAPI.refreshArea()
      checkAreaMaintenanceStatus();
    }, time);
  }

  // 检查当前已选大区的维护状态
  function checkAreaMaintenanceStatus() {
    try {
      var areaId = $("#has_area_name").attr("currId")
      if (!areaId) {
        return; // 未选择大区，不处理
      }
      var nowAreaStatus = $("#" + areaId).attr('areastatus')
      if (nowAreaStatus) {
        // 已解除维护，重新渲染按钮状态
        $("#head_fire").removeClass("act")
        renderAreaButton()
      }
    } catch (error) {

    }
  }

  //确认选择大区（新按钮）
  $('#server_confirm_btn').on("click", function() {
    if(mainObj.currName == ''){
      alert('Please select a server!')
      return
    }
    $('.server_box').hide()
    $('.server_box_overlay').hide()
    $('#has_area_name').html(mainObj.currName)
    $("#has_area_name").attr("currAreaStatus", mainObj.currAreaStatus)
    $("#has_area_name").attr("currId", mainObj.currId)

    var statusClass = APIHandle.getAreaStatusClass(mainObj.currAreaStatus)
    var alterSelectAreaHtml = mainObj.currName + '<span class="server_status_dot ' + statusClass + '" style="margin: 0px 5px;"></span>'
    $('#has_area_name2').html(alterSelectAreaHtml)

    LauncherAPI.selectServer("#" + mainObj.currId)
    //LauncherSDK.UpdateWindow()

    // 重新拉取最新的区服状态，确保按钮状态刷新
    LauncherAPI.refreshArea()
    renderAreaButton()
  });

  // 根据当前大区状态渲染按钮
  function renderAreaButton() {
    var areaId = mainObj.currId
    var latestStatus = $("#" + areaId).attr('areastatus')
    mainObj.currAreaStatus = latestStatus
    $("#has_area_name").attr("currAreaStatus", latestStatus)

    if (latestStatus == 4) {
      // 维护中 - 检查是否需要更新
      var localVerCode = LauncherAPI.getLocalVerCode()
      var serverVerCode = LauncherAPI.getServerLatestVerCode()
      if (LauncherSDK.HasUpdate(localVerCode, serverVerCode, $("#maxVersionVal").text())) {
        // 有更新版本，允许点击更新
        LauncherAPI.btnStatusChange("startUpdate")
      } else {
        // 无更新版本，显示维护按钮
        LauncherAPI.btnStatusChange("maintained")
      }
    } else if (latestStatus) {
      // 非维护中，调用 versionRender 渲染按钮
      LauncherAPI.versionRender()
    } else {
      // 状态未知，使用默认显示
      $(".btn_begin_box").show()
      $(".ending_box").hide()
    }
  }


   //点击开始更新按钮
  $('#btn_update_new_n').on("click", function() {
    //var ret = LauncherSDK.CheckRelatedAppExistStatus();
    //开始后显示取消事件
    LauncherAPI.updateGame()
  });

  //点击启动游戏
  $('#btn_begin_n').on("click", function() {
    if (!LauncherSDK.areaEnable) {
      LauncherAPI.startGame()
      return
    }
    // 先判断区状态
    LauncherAPI.refreshArea()
    var areaId = $("#has_area_name").attr("currId")
    var nowAreaStatus = $("#" + areaId).attr('areastatus')
    if (nowAreaStatus == 4) {
      alert("Under maintenance")
      $(".btn_begin_box").hide()
      $(".ending_box").show()
    } else {
      LauncherAPI.startGame()
    }
  });

  //点击取消更新按钮
  $('#btn_cancel_new_n').on("click", function() {
    //取消更新事件
    LauncherAPI.stopUpdateGame()
  });

  // 点击更换大区
  $('#area_update_btn').on("click", function() {
    
    // 显示大区弹窗
    LauncherAPI.refreshArea()
    // $('.server_box_overlay').show();
    $('.server_box').show();
  });

  //选择大区界面点击返回
  $('#alist_backbtn').on("click", function(e) {
    // 隐藏大区弹窗
    $('.server_box').hide();
    $('.server_box_overlay').hide();
  });

  // 点击遮罩层关闭弹框
  $('.server_box_overlay').on("click", function() {
    $('.server_box').hide();
    $('.server_box_overlay').hide();
  });

  // 阻止点击弹框时关闭遮罩层（阻止事件冒泡）
  $('.server_box').on("click", function(e) {
    e.stopPropagation();
  });

  var speedLimitInputTimer;
  // 防抖函数（减少频繁触发）
  function debounce(func, delay) {
    return function() {
        clearTimeout(speedLimitInputTimer);
        speedLimitInputTimer = setTimeout(func, delay);
    };
  }
  // 监听输入事件（兼容 IE7+ 和现代浏览器）
  $('#speed_limit').bind('input propertychange', debounce(function() {
    var $this = $('#speed_limit');
    var val = $this.val();
    var cleanVal = val.replace(/\D/g, '').substr(0, 7);
    cleanVal = Number(cleanVal || 0);
    $this.val(cleanVal);
  }, 200));

  // blur事件
  $('#speed_limit').on('blur', function() {
      var $this = $(this);
      try {
        var numVal = Number($this.val());
        if(isNaN(numVal)){
          $this.val(200);
        } else if(numVal < 200){
          $this.val('200');
        } else if(numVal > 9999999){
          $this.val('9999999');
        } else {
          $this.val(numVal);
        }
      } catch (e) {
          $this.val(200);
      }
  });

  // 自定义dpi大小
  $(".dpi_box").click(function() {
    $('.dpi_box').removeClass('act');
    $(this).addClass('act');
  });

  // 点击维护中 手动触发刷新
  var btn_maintained_flag = true
  $("#ending_n").on("click", function() {
    if (btn_maintained_flag) {
      try {
        btn_maintained_flag = false
        // 先判断区状态
        LauncherAPI.refreshArea()
        var areaId = $("#has_area_name").attr("currId")
        var nowAreaStatus = $("#" + areaId).attr('areastatus')
        if (nowAreaStatus != 4) {
          $("#head_fire").removeClass("act")
          LauncherAPI.versionRender()
        }
      } catch (error) {
        
      }
      btn_maintained_flag = true
    }
  })

});
  
