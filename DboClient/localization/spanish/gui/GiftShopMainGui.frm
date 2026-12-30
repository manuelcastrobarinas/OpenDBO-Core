dialog dlgMain
{
	x	= 200;
 	y 	= 100;
	width	= 508;
	height	= 480;

	titlebar_x		= 0;
	titlebar_y		= 0;
	titlebar_width		= 465;
	titlebar_height		= 20;

	surface_file = "GiftShopMainGui.srf";
	surface	     = "srfDialog";

	button	ExitButton
	{
		x		= 488;
		y		= 4;
		width		= 16;
		height		= 16;

		surface_file 	= "GameCommon.srf";
		surface_up 	= "srfClose2BtnUp";
		surface_down 	= "srfClose2BtnDown";
		surface_focus 	= "srfClose2BtnFoc";
		surface_disable	= "srfClose2BtnDis";
	}

	tabbutton TabButton
	{
		x 	= 20;
		y 	= 30;
		width	= 467;
		height	= 22;

		surface_file 	= "GiftShopMainGui.srf";
		initindex	= 0;

		surface_left	= srfTabLeft;
		surface_center	= srfTabCenter;
		surface_right	= srfTabRight;

		surface_sel_left	= srfTabSelLeft;
		surface_sel_center	= srfTabSelCenter;
		surface_sel_right	= srfTabSelRight;

		surface_foc_left	= srfTabFocLeft;
		surface_foc_center	= srfTabFocCenter;
		surface_foc_right	= srfTabFocRight;

		surface_line		= srfTabLine;

		tabtext_margin_x	= 8;
		tabtext_margin_y	= 3;
		tab_unsel_width		= 69;
	}

	panel ItemPanel0
	{
		x	= 20;
	 	y 	= 62;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	panel ItemPanel1
	{
		x	= 20;
	 	y 	= 116;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	panel ItemPanel2
	{
		x	= 20;
	 	y 	= 170;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	panel ItemPanel3
	{
		x	= 20;
	 	y 	= 224;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	panel ItemPanel4
	{
		x	= 20;
	 	y 	= 278;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	panel ItemPanel5
	{
		x	= 20;
	 	y 	= 332;
		width	= 471;
		height	= 47;

		surface_file 	= "GiftShopMainGui.srf";
		surface		= "ItemPanel";
	}

	button PrePageButton
	{
		x	= 356;
	 	y 	= 406;
		width	= 33;
		height	= 21;

		surface_file 	= "GiftShopMainGui.srf";
		surface_up   	= "srfPrePageButton";
		surface_focus  	= "srfPrePageButtonFocus";
		surface_down   	= "srfPrePageButtonDown";
		surface_disable	= "srfPrePageButtonDis";
	}

	button NextPageButton
	{
		x	= 465;
	 	y 	= 406;
		width	= 33;
		height	= 21;

		surface_file 	= "GiftShopMainGui.srf";
		surface_up   	= "srfNextPageButton";
		surface_focus  	= "srfNextPageButtonFocus";
		surface_down   	= "srfNextPageButtonDown";
		surface_disable	= "srfNextPageButtonDis";
	}

	staticbox StaticUsePoint
	{
		x	= 383;
	 	y 	= 443;
		width	= 82;
		height	= 20;

		font_name       	= Default;

		//font_height		= 100;
		text_style		= right;
		text_color_red		= 255;
		text_color_green	= 255;
		text_color_blue		= 255;

		surface_file        	= "GiftShopMainGui.srf";
		surface	            	= "MoneyBackPanel";
	}

	staticbox StaticICon
	{
		x	= 466;
	 	y 	= 445;
		width	= 17;
		height	= 15;

		font_name       	= Default;
		enabled         	= false;

		//font_height		= 100;
		text_style		= right;
		text_color_red		= 255;
		text_color_green	= 255;
		text_color_blue		= 255;

		surface_file        	= "GiftShopMainGui.srf";
		surface	            	= "WPIcon";
	}

	button BtnHoipoiMixOpen
	{
		x			= 27;
		y			= 414;
		width 			= 36;
		height 			= 36;

		surface_file 		= "GiftShopMainGui.srf";
		surface_up	 	= "srfHoipoiBtnUp";
		surface_focus 		= "srfHoipoiBtnFocus";
		surface_down		= "srfHoipoiBtnDown";
		surface_disable		= "srfHoipoiBtnDisable";
	}
}
