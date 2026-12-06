$.support.cors = true;

function loadData(_url, data, fn) {
	var url = _url + "?" + data + "&callback=" + fn;
	var t = document.createElement("script");
	(t.src = url), (t.type = "text/javascript"), (t.async = !0);
	document.getElementsByTagName("head")[0].appendChild(t);
	t.onload = function () {
		document.getElementsByTagName("head")[0].removeChild(t);
	};
}

function loadLunboData() {
	// Remote (sdo) banner removed: nothing to fetch, just release the page's ajax gate.
	window.ajaxRequestCount++;
	return;
	// 生成随机时间戳
	var timestamp = new Date().getTime();
	$.ajax({
		url: "https://cq.web.sdo.com/client/news/banner.ashx?t="+timestamp,
		type: "GET",
		dataType: "json", //指定服务器返回的数据类型
		success: function (data) {
			lundivFun(data);
			window.ajaxRequestCount++;
			LauncherAPI.openUrlHandle();
		}
	});
}

// 页面加载完成后初始化
$(document).ready(function() {
	loadLunboData();
});

function lundivFun(data) {
	if (data.length > 0) {
		var html = "";
		for (var i = 0; i < data.length; i++) {
			var item = data[i]
			if (i == 0) {
				html += '<li class="dis">';
			} else {
				html += '<li class="">';
			}
			if (item.pic_url) {
				html += '<a class="open-url" href="' + item.jump_url + '" target="_blank"><img src="' + item.pic_url + '"></a></li>';
			}
		}
		$("#lundiv").html(html);
		smLunbo();
	}
}

var lunboObject;
var lunboPaused = false;  // stopLunBo 后不再自动恢复，避免 clear 后 hover 又拉起

function showSys(num) {
	$("#lunsrol li").removeClass().eq(num).addClass("on").siblings().removeClass("on");
	$("#lundiv li").removeClass().eq(num).show().siblings().hide();
}

function smLunbo() {
	lunboPaused = false;
	clearTimeout(lunboObject);
	lunboObject = null;
	// 先解绑，避免 smLunbo 多次调用时重复绑定导致多个定时器
	$("#lunsrol").off("mouseenter mouseleave");
	$("#lunsrol li").off("mouseenter mouseleave");
	$("#lundiv").off("mouseenter mouseleave");
	//小轮播滚动
	var len = $("#lundiv li").length;
	var index = 0;
	$("#lunsrol").empty();
	var tmpLunsrol = "";
	for (i = 0; i < len; i++) {
		tmpLunsrol += '<li></li>'
	}
	$("#lunsrol").html(tmpLunsrol);
	// 初始化显示第一个轮播图项
	showSys(index);

	function ziDong() {
		if (lunboPaused) return;
		if (index >= len-1) {
			index = 0;
		} else {
			index = index + 1;
		}
		showSys(index);
		lunboObject = setTimeout(ziDong, 3000);
	}
	lunboObject = setTimeout(ziDong, 3000);
	$("#lunsrol li").hover(function () {
		clearTimeout(lunboObject);
		lunboObject = null;
		index = $(this).index();
		showSys(index);
	});
	$("#lundiv").hover(
		function () {
			clearTimeout(lunboObject);
			lunboObject = null;
		},
		function () {
			if (!lunboPaused) {
				lunboObject = setTimeout(ziDong, 3000);
			}
		}
	);
}