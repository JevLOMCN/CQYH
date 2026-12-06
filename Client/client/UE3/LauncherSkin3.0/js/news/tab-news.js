// 先定义一个兼容函数（建议放在代码开头或公共库中）
if (typeof Array.isArray === 'undefined') {
    Array.isArray = function(arg) {
        return Object.prototype.toString.call(arg) === '[object Array]';
    };
}
// 标签页新闻列表管理
var NewsManager = {
	// 所有数据
	allData: {},
	// 动态生成的标签页配置
	tabConfig: {},
	// 最大显示条数
	maxItems: 7,
	
	// 初始化
	init: function() {
		// 兼容IE7的随机数生成
		if (typeof Math.random === 'undefined') {
			// 如果Math.random不存在（极不可能），使用替代方案
			Math.random = function() {
				return new Date().getTime() % 1000 / 1000;
			};
		}
		var self = this;
		// 一次性加载所有数据
		this.loadAllData();
		NewsManager.loopLoad();
	},
	loopLoad: function() {
		var timeout = 1000 * 60 * 5;
		var randomNum = Math.floor(Math.random() * 30);
		timeout = timeout + randomNum * 1000;
		setTimeout(function(){
			NewsManager.loadAllData();
			loadLunboData();
			NewsManager.loopLoad();
		}, timeout);
	},
	// 加载所有数据
	loadAllData: function() {
		// Remote (sdo) news removed: show the empty state and release the page's ajax gate.
		this.processAllData({});
		window.ajaxRequestCount++;
		return;
		var self = this;
		// 生成随机时间戳
		var timestamp = new Date().getTime();
		
		// 使用jQuery的ajax方式加载JSONP数据
		$.ajax({
			url: "https://cq.web.sdo.com/client/news/list.ashx?t=" + timestamp,
			type: "GET",
			dataType: "json",
			success: function(data) {
				self.processAllData(data);
				window.ajaxRequestCount++;
				LauncherAPI.openUrlHandle();
			},
			error: function(xhr, status, error) {
				console.log("Failed to load news data: " + error);
				window.ajaxRequestCount++;
			}
		});
	},
	
	// 处理所有数据
	processAllData: function(data) {
		// 存储所有数据 - 数据格式为 [{"title": "公告", "data": [...]}, ...]
		if (data && typeof data === "object") {
			this.allData = data;
		} else {
			this.allData = {};
		}
		
		// 动态生成标签页
		this.generateTabs();
		
		// 渲染默认标签页（第一个）
		var firstTab = this.getFirstTabName();
		if (firstTab) {
			this.switchTab(firstTab);
		}
	},
	
	// 动态生成标签页
	generateTabs: function() {
		// 清空旧的配置
		this.tabConfig = {};
		
		// 获取所有分类名称（key）
		var categoryNames = [];
		
		// 为每个分类创建标签页配置
		for (var i = 0; i < this.allData.length; i++) {
			var item = this.allData[i];
			var categoryName = item.title
			categoryNames.push(categoryName);
			var categoryData = item.data;
			
			// 限制最多6条数据
			var limitedData = [];
			if (categoryData && Array.isArray(categoryData)) {
				for (var j = 0; j < categoryData.length && j < this.maxItems; j++) {
					limitedData.push(categoryData[j]);
				}
			}
			
			this.tabConfig[categoryName] = {
				filteredData: limitedData
			};
		}
		
		// 添加固定的"More"标签页
		this.tabConfig["More"] = {
			filteredData: []
		};
		
		// 动态生成HTML结构
		this.renderTabNav();
		this.renderTabContent();
	},
	
	// 渲染标签页导航
	renderTabNav: function() {
		var navHtml = "";
		var firstTab = true;
		
		// 生成所有动态标签页
		for (var tabName in this.tabConfig) {
			if (tabName != "More") {
				var activeClass = firstTab ? " active" : "";
				navHtml += '<a href="javascript:;" class="tab-item' + activeClass + '" data-tab="' + tabName + '">' + tabName + '</a>';
				firstTab = false;
			}
		}
		
		// 添加固定的"More"标签页
		navHtml += '<a href="https://cq.web.sdo.com/web4/list.aspx" class="tab-item open-url" data-tab="More" style="float: right;font-size: 13px;">More</a>';
		
		$(".tab-nav").html(navHtml);
		
		// 绑定点击事件
		var self = this;
		$(".tab-item").on("click", function() {
			var tabName = $(this).attr("data-tab");
			if ("More" == tabName) {
				return;
			}
			self.switchTab(tabName);
		});
	},
	
	// 渲染标签页内容区
	renderTabContent: function() {
		var contentHtml = "";
		var firstTab = true;
		
		// 生成所有动态标签页内容
		for (var tabName in this.tabConfig) {
			if (tabName != "More") {
				var activeClass = firstTab ? " active" : "";
				contentHtml += '<div class="tab-pane' + activeClass + '" id="tab-' + tabName + '">';
				contentHtml += '<ul class="listUl" id="boxscroll-' + tabName + '"></ul>';
				contentHtml += '</div>';
				firstTab = false;
			}
		}
		
		// 添加固定的"More"标签页内容
		contentHtml += '<div class="tab-pane" id="tab-More">';
		contentHtml += '<ul class="listUl" id="boxscroll-More"></ul>';
		contentHtml += '</div>';
		
		$(".tab-content").html(contentHtml);
	},
	
	// 获取第一个标签页名称
	getFirstTabName: function() {
		for (var tabName in this.tabConfig) {
			if (tabName != "More") {
				return tabName;
			}
		}
		return "More";
	},
	
	// 切换标签页
	switchTab: function(tabName) {
		// 更新标签页导航状态
		$(".tab-item").removeClass("active");
		$(".tab-item[data-tab='" + tabName + "']").addClass("active");
		
		// 更新内容区显示
		$(".tab-pane").removeClass("active");
		$("#tab-" + tabName).addClass("active");
		
		// 渲染当前标签页数据
		this.renderTabData(tabName);
		LauncherAPI.openUrlHandle();
	},
	
	// 渲染标签页数据
	renderTabData: function(tabName) {
		var config = this.tabConfig[tabName];
		if (!config) {
			return;
		}
		
		var filteredData = config.filteredData || [];
		var listHtml = "";
		
		// 渲染数据（最多7条）
		for (var i = 0; i < filteredData.length; i++) {
			var item = filteredData[i];
			if (item) {
				listHtml += "<li>";
				// 数据格式: { id, title, pubdate, url }
				var href = item.url || item.Url || item.outLink || item.OutLink || "";
				if (!href) {
					href = "javascript:;";
				}
				var title = item.title || item.Title || "";
				var date = item.pubdate || item.PubDate || "";
				var styleClass = item.style || ""
				listHtml += '<div style="overflow: hidden;">';
				listHtml += '<div style="width: 80%; float: left;">';
				listHtml += '<a class="open-url ' + styleClass + '" target="_blank" href="' + href + '">' + title + "</a>";
				listHtml += '</div>';
				listHtml += '<div style="width: 20%; float: left;">' + date + '</div>';
				listHtml += '</div>';
				listHtml += "</li>";
			}
		}
		
		if (listHtml === "") {
			listHtml = "<li style='text-align:center;color:#8a8a8a;'>No data</li>";
		}
		
		$("#boxscroll-" + tabName).html(listHtml);
	}
};

function loadCSS(href) {
	var link = document.createElement('link');
    link.rel = 'stylesheet';
    link.href = href;
    
    // 使用 getElementsByTagName 获取 head 元素
    var head = document.getElementsByTagName('head')[0];
    head.appendChild(link);
}

loadCSS('./css/news/tab-news.css');

// 页面加载完成后初始化
$(document).ready(function() {
	// tab-nav  标签页导航
	// tab-content  标签页内容区
	var templateNewsDiv = '<div class="tab-nav"></div>' +
							'<div class="tab-content"></div>'
	$("#news_div").html(templateNewsDiv)
	NewsManager.init();
	LauncherAPI.openUrlHandle();
});
