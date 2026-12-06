$.support.cors = true;
$(document).ready(function () {
  //右侧===================================
  $('#btn_rt_close').on("click", function() {
    $('.rt_cls').hide();
    $('.rt_open_line').show();
    setTimeout(function() {
      LauncherSDK.UpdateWindow();
    }, 10);
  });
  $('#btn_rt_open').on("click", function() {
    $('.rt_cls').show();
    $('.rt_open_line').hide();
    setTimeout(function() {
      LauncherSDK.UpdateWindow();
    }, 10);
  });


  function navBottomFun(data) {
    if (data.Code == 0 && data.RecordCount > 0) {
      var html = "";
      for (var i = 0; i < data.Data.length; i++) {
        html += '<div class="rt_bottom_item rt_bottom_item'+i+'">';
        if(data.Data[i].OutLink==''){
          html += '<div class="rt_hover_pop">';
          html += '<img src="'+data.Data[i].Summary+'" alt="">';
          html += '</div>';
          html += '<a data-need="1" class="rt_bottom_item_a open-url" href="javascript:;" style="background-image: url('+data.Data[i].HomeImagePath+');background-repeat: no-repeat;"></a>';
        }else{
          html += '<a data-need="0" target="_blank" class="rt_bottom_item_a open-url" style="background-image: url('+data.Data[i].HomeImagePath+');background-repeat: no-repeat;" href="'+data.Data[i].OutLink+'"></a>';
        }
        html += '</div>';
      }
      $("#rt_bottom_ul").html(html);
    }
  }

  $(document).on('mouseenter', '.rt_bottom_item_a', function() {
    var n = $(this).attr('data-need');
    if(n==1){
      $(this).prev().show();
    }
  });
  $(document).on('mouseleave', '.rt_bottom_item_a', function() {
    var n = $(this).attr('data-need');
    if(n==1){
      $(this).prev().hide();
    }
  });

  // ==============================
// 页面加载完成后初始化
$(document).ready(function() {
  // $.ajax({
  //   url: "https://cqnews.web.sdo.com/api/news/newsList?gameCode=ff&CategoryCode=8190&pageIndex=0&pageSize=6",
  //   type: "GET",
  //   dataType: "jsonp", //指定服务器返回的数据类型
  //   success: function (data) {
  //     navLoadFun(data);
  //     window.ajaxRequestCount++;
  //     LauncherAPI.openUrlHandle();
  //   }
  // });



  navBottomFun(bottomMenus);
  window.ajaxRequestCount++;
  LauncherAPI.openUrlHandle();

  navLoadFun(rtMenus);
  window.ajaxRequestCount++;
  LauncherAPI.openUrlHandle();
});

navBottomFun(bottomMenus);
window.ajaxRequestCount++;
LauncherAPI.openUrlHandle();

navLoadFun(rtMenus);
window.ajaxRequestCount++;
LauncherAPI.openUrlHandle();


  function navLoadFun(data) {
    if (data.Code == 0 && data.RecordCount > 0) {
      var html = "";
      for (var i = 0; i < data.RecordCount; i++) {
        html += '<div class="rt_item rt_item'+i+'">';
        html += '<a target="_blank" class="rt_item_a open-url" href="'+data.Data[i].OutLink+'">';
        html += '<span class="rt_item_icon" style="background-image: url('+data.Data[i].HomeImagePath+');background-repeat: no-repeat;"></span>';
        html += '<span class="rt_item_txt">'+data.Data[i].Title+'</span>';
        html += '</a>';
        html += '</div>';
      }
      $("#rt_line_ul").html(html);
    }
  }
})