package ActionScript3.Tips
{
	import scaleform.clik.core.UIComponent;
	import flash.text.TextField;
	import flash.display.MovieClip;
	import flash.geom.Point;
	import flash.external.ExternalInterface;
	import ActionScript3.Tips.ItemTip;
	import ActionScript3.Tips.SkillTip;
	import ActionScript3.Tips.CommonTip;
	import ActionScript3.Tips.MountTip;
	import flash.utils.getDefinitionByName;
	import scaleform.clik.managers.PopUpManager;
	import scaleform.clik.events.ComponentEvent;
	import scaleform.clik.managers.FocusHandler;

	public class MyTooltips extends UIComponent
	{
		public var itemTip:ItemTip;
		public var skillTip:SkillTip;
		public var mountTip:MountTip;
		public var commonTip:CommonTip;
		public var ExtraItemTips:Array;
		var MaxExtraItemTipsCnt:int = 2;
		public var nextSkillTip:SkillTip;
		
		public var CurPriority:int=0;
		
		public function UCShow(v:Boolean, priority:int):void
		{
			if(v)
			{
				PopUpManager.show(this, -1, -1, null, priority);
			}
			else
			{
				if(this.parent)
				{
					this.parent.removeChild(this);
				}
			}
		}

		override protected function configUI():void
		{
			super.configUI();
			itemTip.visible = false;
			skillTip.visible = false;
			commonTip.visible = false;
			mountTip.visible = false;
			this.mouseEnabled=this.mouseChildren=false;
			ExtraItemTips = new Array;
			
			if (null == nextSkillTip)
			{
				nextSkillTip = new Tips_Skill  ;
				if (null != nextSkillTip)
				{
					addChild(nextSkillTip);
					nextSkillTip.name = "nextSkillTip";
					nextSkillTip.x = skillTip.x + skillTip.TipWidth;
					nextSkillTip.y = skillTip.y;
					nextSkillTip.visible = false;
				}
			}
		}

		public function CloseAll():void
		{
			if (itemTip)
			{
				itemTip.visible = false;
			}
			if (skillTip)
			{
				skillTip.visible = false;
			}
			if (mountTip)
			{
				mountTip.visible = false;
			}
			if (commonTip)
			{
				commonTip.visible = false;
			}
			//
			var extraItemTip:ItemTip;
			for( var i = 0; i < MaxExtraItemTipsCnt; ++i )
			{
				extraItemTip = ExtraItemTips[i] as ItemTip;
				if( extraItemTip ){
					extraItemTip.visible = false;
				}
			}
			
			if (nextSkillTip)
			{
				nextSkillTip.visible = false;
			}
		}

		public function ShowTips( Item:MovieClip , TipsType:int , TipsIdx:int ):void
		{
			//Hide all by default; show whichever one is called 
			CloseAll();
			if (Item.parent)
			{
				var pos:Point = new Point  ;
				pos.x = Item.x + Item.width;
				pos.y = Item.y;
				pos = Item.parent.localToGlobal(pos);
				x = pos.x;
				y = pos.y;
			}
			visible = true;
			//ExternalInterface.call("ShowTips",TipsType,TipsIdx ,Item );
		}
		
		//Extra item tooltips
		public function UpdateExtraItemTips( idx:int, itemData:Object ):void
		{
			if( idx < 0 || idx >= MaxExtraItemTipsCnt ){
				return;
			}
			
			var extraItemTip:ItemTip = ExtraItemTips[idx] as ItemTip;
			
			if (null == extraItemTip)
			{
				extraItemTip = new Tips_item();
				if ( extraItemTip == null )
				{
					ExternalInterface.call( "ASTrace", "MyTooltips::configUI could't create ExtraItemTips" );
					return;
				}
				else
				{
					addChild( extraItemTip );
					extraItemTip.name = "extraItemTip"+ idx;
					extraItemTip.x = itemTip.x + itemTip.TipWidth;
					extraItemTip.y = itemTip.y;
					extraItemTip.visible = false;
				}
				
				ExtraItemTips[idx] = extraItemTip;
			}
			
			extraItemTip.updateData( itemData );
		}
		public function SetExtraItemTipsPosX( posX:int ):void
		{
			var curPos:int = posX;

			var extraItemTip:ItemTip;
			for( var i = 0; i < MaxExtraItemTipsCnt; ++i )
			{
				extraItemTip = ExtraItemTips[i] as ItemTip;
				if( extraItemTip ){
					extraItemTip.x = curPos;
					curPos += extraItemTip.TipWidth;
				}
			}
		}
		public function SetExtraItemTipsPosY( posY:int ):void
		{
			var extraItemTip:ItemTip;
			for( var i = 0; i < MaxExtraItemTipsCnt; ++i )
			{
				extraItemTip = ExtraItemTips[i] as ItemTip;
				if( extraItemTip ){
					extraItemTip.y = posY;
				}
			}
		}
		public function GetExtraItemTipsWidth():int
		{
			var maxWidtht:int = 0;
			
			var extraItemTip:ItemTip;
			for( var i = 0; i < MaxExtraItemTipsCnt; ++i )
			{
				extraItemTip = ExtraItemTips[i] as ItemTip;
				if( extraItemTip && extraItemTip.visible ){
					maxWidtht += extraItemTip.TipWidth;
				}
			}
			
			return maxWidtht;
		}
		public function GetExtraItemTipsHeight():int
		{
			var maxHeight:int = 0;
			
			var extraItemTip:ItemTip;
			for( var i = 0; i < MaxExtraItemTipsCnt; ++i )
			{
				extraItemTip = ExtraItemTips[i] as ItemTip;
				if( extraItemTip && extraItemTip.visible ){
					maxHeight = ( maxHeight > extraItemTip.TipHeight ? maxHeight :  extraItemTip.TipHeight );
				}
			}
			
			return maxHeight;
		}
		//
		private function TestCompare()
		{var itemData:ItemTipData = new ItemTipData  ;
			itemData.Id = 1;
			itemData.ItemName = "Dagger";
			itemData.IconName = "MMO_Weapons_Z_Icon.W_Z_2h_l01";
			itemData.PartName = "Hands";
			itemData.IsEquiped = true;
			itemData.Bind="Bound";
			itemData.ColorName = "lv3";
			itemData.Profession = "Assassin";
			itemData.Power = "50000";
			itemData.ItemLevel = " <font color = '#00ff00'>10</font>";
			itemData.RequireLevel = "<font color = '#ffffff'>Item Level: 20</font>";

			itemData.MainParameter = "<p><font>Min Physical ATK: 90-99</font></p>";
			itemData.MainParameter +=  "<p><font>STR: 99</font></p>";
			itemData.MainParameter +=  "<p><font>SPD: 99</font></p>";
			itemData.MainParameter +=  "<p><font>STA: 99</font></p>";
			itemData.bUnIdentified = true;
			/*itemData.RandomParameter = "<p><font>Random Attributes</font></p>";
			itemData.RandomParameter +=  "<p><font>Random Attributes</font></p>";
			itemData.RandomParameter +=  "<p><font>Random Attributes</font></p>";*/
			itemData.EnhanceParameter = "<p><font>SPD +5</font></p>";
			itemData.EnhanceParameter +=  "<p><font>STR +5</font></p>";
			itemData.EnhanceParameter +=  "<p><font>ATK +5</font></p>";
			itemData.EnhanceParameter +=  "<p><font>DEF +5</font></p>";
			itemData.EnhanceParameter +=  "<p><font>Enhance +5</font></p>";
			itemData.EnhanceParameter +=  "<p><font>INT +5</font></p>";
			itemData.WeightParameter="<p><font>Weight +5</font></p>";
			itemData.LuckyParameter = "<font >Luck +1</font>";
			itemData.bShowSuit = false;
			itemData.SuitParameter = "<p><font  >6 pcs: Max Physical Attack 200%</font></p><p><font  >Ox</font></p><p><font  >Awesome Armor</font></p><p><font  >Ox Leggings</font></p><p><font  >Ox Gauntlets</font></p><p><font  >Ox Slippers</font></p>";
			itemData.SuitParameter +=  "<p><font  >2-Piece Set: Awesome A +100</font></p><p><font  >3-Piece Set: Awesome B +200</font></p><p><font  >5-Piece Set: Awesome C +300</font></p>";

			//itemData.SoulParameter = "<font >Worldbreaker</font>";
			//itemData.SoulIconName = "img://MMO_UIIcon.icon.blank";
			//itemData.GemParameter = "<font >Worldbreaker 1</font>";
			//itemData.GemIconName = "img://MMO_UIIcon.icon.blank";
			itemData.ShowSkill = true;
			//itemData.SkillSlotCnt = "<p><font>Inscription Slots: </font><font color = '#00ff00'>1/5</font></p>";
			itemData.SkillName = new Array();
			itemData.SkillName.push("Earthshattering");
			itemData.SkillIconName = new Array();
			itemData.SkillIconName.push("0.TGA");
			itemData.SkillDesc = new Array();
			itemData.SkillDesc.push("Inscription description. Inscription description. Inscription description. Inscription description. Inscription description. Inscription description.");
			
			itemData.ShowSoul = false;
			itemData.SoulName = new Array();
			itemData.SoulName.push("<font color = '#ffff00'>STR +100</font>");
			itemData.SoulName.push("<font color = '#ff0000'>Empty Red Socket</font>");
			itemData.SoulIconType = new Array();
			itemData.SoulIconType.push("soul2");
			itemData.SoulIconType.push("soul1");
			itemData.SoulIconName = new Array();
			//itemData.SoulIconName.push("1.TGA");
			itemData.SoulIconName.push("");
			itemData.SoulIconName.push("");
			
			itemData.WeatherParameter = "Thunderstrike";
			itemData.AddParameter = "Sample item description";
			itemData.SignParameter = "<font >Signed by <font color = '#00ff00'>Brother Sharp</font></font>";
			itemData.Duration = "<font  >99/100</font>";
			//itemData.Price = "9999";
			itemData.ExpireTime = "1987-10-19";
			itemData.Damage = 1000;
			itemData.Life = 5000;
			itemData.ForbidSell="";
			//itemData.MoneType = "gold";
			itemData.Money = "1<IMG  SRC='img://MMO_UIIcon.MoneyIcon.MoneyGold_S'>";
			itemData.ForbidDecompose = "<font color = '#ff0000'>Cannot Salvage</font>";
			itemData.ForbidTrade = "<font color = '#ff0000'>Cannot Trade</font>";
			itemData.bShowItemEffect = false;
			itemData.ReputationText = "omg\nomg";
			
			UpdateExtraItemTips( 0, itemData );
			SetExtraItemTipsPosX( itemTip.x + itemTip.TipWidth );
			//testItem.updateData(itemData);
		}
		public function TestMainItemTip():void
		{var itemData:ItemTipData = new ItemTipData  ;
			itemData.IsCompare = false;
			itemData.Id = 1;
			itemData.ItemName = "Thunderbolt Helmet";
			itemData.IconName = "0.TAG";
			itemData.PartName = "<font color='#fff9f2' >Helmet</font>";
			itemData.IsEquiped = false;
			itemData.IsEquip = true;
			itemData.Bind="";
			itemData.ColorName = "lv3";
			itemData.Profession = "<p>Warrior </p>";
			itemData.Power = "92";
			itemData.ItemLevel = "<p align='left'><font color='#9d9d9d' >Item Level: Lv. 25</font></p>"
			itemData.RequireLevel = "Required Level: Lv. 36";

			itemData.MainParameter = "<font color='#ffffff' ><p>Magic Defense 25</p></font>";
			itemData.bUnIdentified = false;
			itemData.RandomParameter = "<p align='left'><font color='#1eff00' >Max HP +24</font></p><p align='left'><font color='#1eff00' >VIT +40</font></p>";
			itemData.EnhanceParameter = "<p align='left'><font color='#C7B377' >Enhance Level: </font><font color='#1eff00' >Divine Dragon Crest +10</font></p><font color='#71d5ff' >Max HP +15%</p><br></p></font>";
			itemData.LuckyParameter = "";
			
			itemData.bShowSuit = true;
			itemData.SuitParameter = "<p align='left'><font color='#ffd100' >Warrior Will ( 2/7 )</font></p><p align='left'><font color='#fff468' >Thunderbolt Helmet</font></p><p align='left'><font color='#fff468' >Dark Gold Pauldrons</font></p><p align='left'><font color='#9d9d9d' >Demon Slayer Armor</font></p><p align='left'><font color='#9d9d9d' >Dragonscale Greaves</font></p><p align='left'><font color='#9d9d9d' >Soulbreaker Belt</font></p><p align='left'><font color='#9d9d9d' >Thunder Bracers</font></p><p align='left'><font color='#9d9d9d' >Storm Boots</font></p><p align='left'><font color='#fff468' >2 pcs: Max HP +120</font></p><p align='left'><font color='#9d9d9d' >4 pcs: Physical Crit Rate +3%</font></p><p align='left'><font color='#9d9d9d' >7 pcs: Crit Damage Multiplier +20%</font></p>";

			//itemData.SoulParameter = "<font >Worldbreaker</font>";
			//itemData.SoulIconName = "img://MMO_UIIcon.icon.blank";
			//itemData.GemParameter = "<font >Worldbreaker 1</font>";
			//itemData.GemIconName = "img://MMO_UIIcon.icon.blank";
			itemData.ShowSkill = false;/*
			itemData.SkillSlotCnt = "<p><font>Inscription Slots: </font><font color = '#00ff00'>1/5</font></p>";
			itemData.SkillName = new Array();
			itemData.SkillName.push("Earthshattering");
			itemData.SkillIconType = new Array();
			itemData.SkillIconType.push("Slot0");
			itemData.SkillIconName = new Array();
			itemData.SkillIconName.push("0.TGA");
			*/
			itemData.ShowSoul = true;
			itemData.SoulName = new Array();
			itemData.SoulName.push("<font color = '#ffff00'>STR +100</font>");
			itemData.SoulName.push("<font color = '#ff0000'>Empty Red Socket</font>");
			itemData.SoulIconType = new Array();
			itemData.SoulIconType.push("soul2");
			itemData.SoulIconType.push("soul1");
			itemData.SoulIconName = new Array();
			//itemData.SoulIconName.push("1.TGA");
			itemData.SoulIconName.push("");
			itemData.SoulIconName.push("");
			
			itemData.WeatherParameter = "";
			itemData.AddParameter = "<font color='#ffffff' >In the name of heroes, receive the protection of the mighty. A sacred helm forged by a grandmaster, unstoppable as a descending demon.</p><br></p>";
			itemData.SignParameter = "";
			itemData.Duration = "<font color='#ffe599' >Durability: </font><p align='left'><font color='#ffe599' >21/150</font></p>";
			itemData.ExpireTime = "";
			itemData.Damage = 0;
			itemData.Life = 0;
			itemData.ForbidSell="";
			itemData.Money = "<font color='#ffe599' >Sell Price: </font>2160<IMG  SRC='img://MMO_UIIcon.MoneyIcon.MoneyGold_S'/>";
			itemData.ForbidDecompose = "";
			itemData.ForbidTrade = "";
			itemData.bShowItemEffect = false;
			itemData.ReputationText = "";
			
			itemTip.updateData( itemData );
			//testItem.updateData(itemData);
		}
	}
}//Set tips.visible = true in code