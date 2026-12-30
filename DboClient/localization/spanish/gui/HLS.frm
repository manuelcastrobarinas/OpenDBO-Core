dialog dlgMain
{
	x	= 35;
 	y 	= 0;
	width	= 954;
	height	= 634;

	titlebar_x		= 0;
	titlebar_y		= 0;
	titlebar_width		= 954;
	titlebar_height		= 40;
	
	// Hoipoi Luxury Shop background surface
	surface_file = "HLS.srf";
	surface	= "srfDlgBackLeftTop";
	surface = "srfDlgBackRightTop";
	surface = "srfDlgBackLeftBottom";
	surface = "srfDlgBackRightBottom";
	
	// Hoipoi Luxury Shop Title
	staticbox stbHLSTitle
	{
		x		= 45;
		y		= 4;
		width 	= 168;
		height 	= 26;
		
		text_style = left;
		text_color_red = 255;
		text_color_green = 255;
		text_color_blue = 255;
		font_attribute = 0;
		font_height = 90;
		enabled = false;
	}
	
	inputbox ipbHLSSearch
	{
		x 		= 614;
		y 		= 22;
		width 		= 150;
		height 		= 132;

		text_color_red	= 255;
		text_color_green = 192;
		text_color_blue	= 0;	

		font_name	= detail;

		font_width	= 100;
		font_height	= 90;

		enabled		= true;
		readonly	= false;
	}
	
	// Search Button
	button btnSearch
	{
		x		= 777;
		y		= 16;
		width		= 63;
		height		= 23;

		surface_file 	= "HLS.srf";
		surface_up 	= "srfSearchBtnUp";
		surface_down 	= "srfSearchBtnDown";
		surface_focus 	= "srfSearchBtnFocus";
		surface_disable = "srfSearchBtnDown";
	}

	button btnInitSearchList
	{
		x		= 851;
		y		= 16;
		width		= 63;
		height		= 23;

		surface_file 	= "HLS.srf";
		surface_up 	= "srfInitSearchListBtnUp";
		surface_down 	= "srfInitSearchListBtnDown";
		surface_focus 	= "srfInitSearchListBtnFoc";
		surface_disable = "srfInitSearchListBtnDown";
	}
		
	// Close Button
	button btnClose
	{
		x = 933;
		y = 4;
		width = 16;
		height = 16;
		
		surface_file 	= "HLS.srf";
		surface_up 		= "srfClose2BtnUp";
		surface_down 	= "srfClose2BtnDown";
		surface_focus 	= "srfClose2BtnFoc";
		surface_disable	= "srfClose2BtnDis";
	}		
	
	// DobleLeft Button
	button btnProductFirstList
	{
		x	= 601;
		y	= 508;
		width = 33;
		height = 21;

		surface_file	= "HLS.srf";
		surface_up 		= "srfDoubleLeftBtnUp";
		surface_down 	= "srfDoubleLeftBtnDown";
		surface_focus 	= "srfDoubleLeftBtnFocus";
		surface_disable = "srfDoubleLeftBtnDown";
	}
	
	// Left Button
	button btnProductPrevList
	{
		x	= 636;
		y	= 508;
		width = 33;
		height = 21;

		surface_file	= "HLS.srf";
		surface_up 		= "srfLeftBtnUp";
		surface_down 	= "srfLeftBtnDown";
		surface_focus 	= "srfLeftBtnFocus";
		surface_disable = "srfLeftBtnDown";
	}
	
	// Current Page / Total Page
	staticbox stbPage
	{
		x	= 673;
		y	= 510;
		width = 73;
		height = 20;
		
		surface_file = "HLS.srf";
		surface = "srfPageBack";
		
		text_style = center;
		text_color_red = 244;	
		text_color_green = 215;
		text_color_blue = 98;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}
	
	// Right Button
	button btnProductNextList
	{
		x	= 750;
		y	= 508;
		width = 33;
		height = 21;

		surface_file	= "HLS.srf";
		surface_up 		= "srfRightBtnUp";
		surface_down 	= "srfRightBtnDown";
		surface_focus 	= "srfRightBtnFocus";
		surface_disable = "srfRightBtnDown";
	}
	
	// Doble Right Button
	button btnProductLastList
	{
		x	= 785;
		y	= 508;
		width = 33;
		height = 21;

		surface_file	= "HLS.srf";
		surface_up 		= "srfDoubleRightBtnUp";
		surface_down 	= "srfDoubleRightBtnDown";
		surface_focus 	= "srfDoubleRightBtnFocus";
		surface_disable = "srfDoubleRightBtnDown";
	}
	
	dialog dlgBanner
	{
		x	= 100;
		y	= 541;
		width = 250;
		height = 80;
	}

	// Have Cash Title
	staticbox stbHaveCashTitle
	{
		x		= 735;
		y		= 550;
		width 	= 61;
		height 	= 18;
		
		text_style = right;
		text_color_red = 255;
		text_color_green = 255;
		text_color_blue = 255;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}
	
	// Have Cash
	staticbox stbHaveCash
	{
		x		= 803;
		y		= 550;
		width 	= 115;
		height 	= 14;
		
		text_style = right;
		text_color_red = 255;
		text_color_green = 126;
		text_color_blue = 0;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}	
    // Cash Mark
	panel pnlHaveCashMark
	{
		x	= 921;
		y	= 548;
		width = 16;
		height = 16;

		surface_file = "HLS.srf";
		surface = "srfCashMark";
	}

// Have EventCoin Title
	staticbox stbHaveEventCoinTitle
	{
		x		= 730;
		y		= 572;
		width 	= 66;
		height 	= 18;
		
		text_style = right;
		text_color_red = 255;
		text_color_green = 255;
		text_color_blue = 255;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}
	
	// Have Cash
	staticbox stbHaveEventCoin
	{
		x		= 803;
		y		= 574;
		width 	= 115;
		height 	= 14;
		
		text_style = right;
		text_color_red = 255;
		text_color_green = 126;
		text_color_blue = 0;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}	
    // Cash Mark
	panel pnlHaveEventCoinMark
	{
		x	= 921;
		y	= 572;
		width = 16;
		height = 16;

		surface_file = "HLS.srf";
		surface = "srfEventCoinMark";
	}

    // Have WaguCoin Title
	staticbox stbHaveWaguCoinTitle
	{
		x		= 735;
		y		= 574;
		width 	= 61;
		height 	= 18;

		text_style = right;
		text_color_red = 255;
		text_color_green = 255;
		text_color_blue = 255;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}

	// Have WaguCoin
	staticbox stbHaveWaguCoin
	{
		x		= 803;
		y		= 574;
		width 		= 115;
		height 		= 14;

		text_style = right;
		text_color_red = 255;
		text_color_green = 126;
		text_color_blue = 0;
		font_attribute = 0;
		font_height = 90;
		font_name = detail;
	}	
    // WaguCoin Mark
	panel pnlHaveWaguCoinMark
	{
		x	= 921;
		y	= 572;
		width	= 16;
		height	= 16;

		surface_file	= "HLS.srf";
		surface		= "srfWaguCoinMark";
	}

	// Yadrat Store
	button btnYadrat
	{
		x	= 731;
		y	= 590;
		width	= 105;
		height	= 30;

		surface_file	= "HLS.srf";		
		surface_up 	= "srfBlueBtnUp";
		surface_down 	= "srfBlueBtnDown";
		surface_focus 	= "srfBlueBtnFocus";
		surface_disable = "srfBlueBtnDown";
	}
	
	// Cash Re-Charge
	button btnCashRecharge
	{
		x	= 837;
		y	= 590;
		width	= 105;
		height	= 30;

		surface_file	= "HLS.srf";
		surface_up 	= "srfBlueBtnUp";
		surface_down 	= "srfBlueBtnDown";
		surface_focus 	= "srfBlueBtnFocus";
		surface_disable = "srfBlueBtnDown";
	}

	flash flsResult
	{
		x		= 614;
		y		= 50;
		width		= 182;
		height		= 430;
		enabled		= false;
	}
}