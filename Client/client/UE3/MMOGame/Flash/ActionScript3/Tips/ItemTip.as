/********************************************************************
Created:2013/04/18
Filename: ItemTip
file ext:as
Author:hemu@snda
Purpose: Tips System View ItemTip control
*********************************************************************/

package ActionScript3.Tips
{

	import ActionScript3.MyPanel;
	import ActionScript3.Tips.SuitAttribute;
	import flash.external.ExternalInterface;

	public class ItemTip extends MyPanel
	{
		public var mainItem:MainItem;
		public var suitAdd:SuitAttribute;
		public var TipData:ItemTipData;
        //public var testItem:BaseTips;
		public var TipHeight:int = 0;
		public var TipWidth:int = 0;

		override protected function configUI():void
		{
			super.configUI();
			this.mouseChildren=false;
			this.mouseEnabled=false;
			//Test();
			//Test2();
		}
		
/*		private function TestItem():void
		{
			var itemData:ItemTipData = new ItemTipData  ;
			itemData.Id = 1;
			itemData.ItemName = "Dagger";
			itemData.IconName = "MMO_Weapons_Z_Icon.W_Z_2h_l01";
			itemData.PartName = "Hands";
			itemData.ItemLevel = " <font color = '#00ff00'>10</font>";
			itemData.RequireLevel = "<font color = '#ffffff'>Item Level: 20</font>";
			itemData.AddParameter = "Sample item description";
			mainItem.updateData( itemData );
		}
		*/
/*		private function Test():void
		{
			var itemData:ItemTipData = new ItemTipData  ;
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
			mainItem.updateData( itemData );
			//testItem.updateData(itemData);
		}*/
		
/*		private function Test2()
		{
			var itemData:ItemTipData = new ItemTipData  ;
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

			itemData.ShowSkill = false;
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
			mainItem.updateData( itemData );
			//testItem.updateData(itemData);
		}*/
		
		public function updateData( itemData:Object ):void
		{
			TipData = itemData as ItemTipData;
			if (null != TipData)
			{
				visible = true;
				mainItem.updateData(itemData);
				var res:int = mainItem.GetAddSuitStartY(suitAdd.GetHeight());
				if (! TipData.IsCompare && res > 0)
				{
					suitAdd.SetData(TipData.SuitParameter);
					suitAdd.y = res;
				}
				else
				{
					suitAdd.visible = false;
				}

				TipHeight = mainItem.TipHeight;
				TipWidth = suitAdd.visible ? suitAdd.TipWidth + mainItem.TipWidth:mainItem.TipWidth;
				ExternalInterface.call( "ASTrace", "TipData suitAdd.TipWidth:"+suitAdd.TipWidth + "TipData MainItem.TipWidth" + mainItem.TipWidth
									   + "TipWidth:" + TipWidth);
			}
			else
			{
				visible = false;
			}
		}
	}
}