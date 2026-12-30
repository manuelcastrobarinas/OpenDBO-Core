// --------------------------------------------------------------------------------------
// π∞¡˙∫–«ÿ GUI
dialog dlgMain
{
	x	= 0;
 	y 	= 0;
	width	= 320;
	height	= 323;
	
	surface_file = "MaterialDisassemble.srf";
	surface = "srfDlgTop";
	surface = "srfDlgMiddle";
	surface = "srfDlgBottom";
	
	titlebar_x		= 0;
	titlebar_y		= 0;
	titlebar_width		= 277;
	titlebar_height		= 20;
	
	// ≈∏¿Ã∆≤πŸ
	staticbox stbTitle
	{
		x	= 30;
	 	y 	= 2;
		width	= 272;
		height	= 17;
		enabled = false;

		text_style	= left;
		text_color_red	= 255;
		text_color_green = 255;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
		text = "DegradaciÛn de material";
	}
	
	// π∞¡˙ ∫–«ÿ ¿ß¬  Group¿« ∆–≥Œ
	panel pnlTopGroup
	{
	    x       = 20;
	    y       = 28;
	    width   = 280;
	    height  = 104;
	    enabled = false;
	    
	    surface_file = "MaterialDisassemble.srf";
	    surface     = "srfTopGroup";
	}
	
	// ∫–«ÿ ¥ÎªÛ
	staticbox stbDisassembleTarget
	{
	    x	= 25;
	 	y 	= 44;
		width	= 100;
		height	= 20;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfCategoryBackPanel";

		text_style	= center;
		text_color_red	= 0;
		text_color_green = 163;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
	    enabled = false;
		
		text = "Objetivo";
	}
	
	// ∫–«ÿ ¥ÎªÛ æ∆¿Ã≈€¿« µﬁ ±◊∏≤
	panel pnlDisassembleTargetSlot
	{
	    x       = 56;
	    y       = 77;
	    width   = 36;
	    height  = 36;
	    enabled = false;
	    
	    surface_file = "MaterialDisassemble.srf";
	    surface     = "srfItemSlot";
	}
	
	// »πµÊ ¿Á∑·
	staticbox stbMaterial
	{
	    x	= 196;
	 	y 	= 44;
		width	= 100;
		height	= 20;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfCategoryBackPanel";

		text_style	= center;
		text_color_red	= 0;
		text_color_green = 163;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
		enabled = false;
		
		text = "Material";
	}
	
	// »πµÊ ¿Á∑· æ∆¿Ã≈€¿« µﬁ ±◊∏≤
	panel pnlDisassembleGetSlot
	{
	    x       = 230;
	    y       = 77;
	    width   = 36;
	    height  = 36;
	    
	    surface_file = "MaterialDisassemble.srf";
	    surface     = "srfItemSlot";
	    enabled = false;
	}
	
	// ∫–«ÿ ¥ÎªÛ æ∆¿Ã≈€¿« µﬁ ±◊∏≤∫Œ≈Õ »πµÊ ¿Á∑· æ∆¿Ã≈€±Ó¡ˆ¿« »≠ªÏ«• ±◊∏≤
	panel pnlDisassembleTargetArrow
	{
	    x       = 104;
	    y       = 75;
	    width   = 120;
	    height  = 40;
	    enabled = false;
	    
	    surface_file = "MaterialDisassemble.srf";
	    surface     = "srfArrowRight";
	}
	
	// π∞¡˙ ∫–«ÿ æ∆∑ß¬  Group¿« ∆–≥Œ
	panel pnlDownGroup
	{
	    x       = 20;
	    y       = 138;
	    width   = 280;
	    height  = 134;
	    enabled = false;
	    
	    surface_file = "MaterialDisassemble.srf";
	    surface     = "srfBottomGroup";
	}
	
	// ∫–«ÿ ¥ÎªÛ¿« ¡æ∑˘
	staticbox stbDisassembleTargetType
	{
	    x	= 28;
	 	y 	= 147;
		width	= 94;
		height	= 23;
		enabled = false;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		
		text = "Metal";
	}
	
	// ¡æ∑˘
	staticbox stbType
	{
	    x	= 123;
	 	y 	= 147;
		width	= 74;
		height	= 23;
		
		text_style	= center;
		text_color_red	= 255;
		text_color_green = 255;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
		enabled = false;
		
		text = "Tipo";
	}
	
	// »πµÊ ¿Á∑·¿« ¡æ∑˘
	staticbox stbMaterialType
	{
	    x	= 198;
	 	y 	= 147;
		width	= 94;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "Metal";
	}
	
	// ∫–«ÿ ¥ÎªÛ¿« æ∆¿Ã≈€ ∑π∫ß
	staticbox stbDisassembleTargetLevel
	{
	    x	= 28;
	 	y 	= 178;
		width	= 94;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "55";
	}
	
	// ∑π∫ß
	staticbox stbLevel
	{
	    x	= 123;
	 	y 	= 178;
		width	= 74;
		height	= 23;
		
		text_style	= center;
		text_color_red	= 255;
		text_color_green = 255;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
		enabled = false;
		
		text = "Nivel";
	}
	
	// »πµÊ ¿Á∑·¿« ∑π∫ß
	staticbox stbMaterialLevel
	{
	    x	= 198;
	 	y 	= 178;
		width	= 94;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "1";
	}
	
	// π∞¡˙ ∫–«ÿ ¥ÎªÛ¿« µÓ±ﬁ
	staticbox stbDisassembleTargetClass
	{
	    x	= 28;
	 	y 	= 210;
		width	= 94;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "Legendario";
	}
	
	// √÷¥Î µÓ±ﬁ
	staticbox stbClass
	{
	    x	= 123;
	 	y 	= 210;
		width	= 74;
		height	= 23;

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 255;
		text_color_blue = 255;

		font_attribute	= 0;
		font_height		= 90;
		enabled = false;
		
		text = "Legendario";
	}
	
	// »πµÊ ¿Á∑·¿« ¿¸º≥
	staticbox stbMaterialClass
	{
	    x	= 198;
	 	y 	= 210;
		width	= 94;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfSmallBackPanel";

		text_style	= center;
		text_color_red	= 255;
		text_color_green = 215;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "Legendario";
	}
	
	// √÷¥Î µÓ±ﬁ »πµÊ »Æ∑¸
	staticbox stbMaxClassPercentage
	{
	    x	= 28;
	 	y 	= 241;
		width	= 264;
		height	= 23;
		
		surface_file = "MaterialDisassemble.srf";
		surface      = "srfBigBackPanel";

		text_style	= center;
		text_color_red	= 0;
		text_color_green = 255;
		text_color_blue = 0;

		font_attribute	= 0;
		font_height		= 90;
		font_name       = "detail";
		enabled = false;
		
		text = "0.00%";
	}
	
	button btnClose
	{
		x		= 300;
		y		= 5;
		width		= 16;
		height		= 16;

		surface_file 	= "GameCommon.srf";
		surface_up 	= "srfClose2BtnUp";
		surface_down 	= "srfClose2BtnDown";
		surface_focus 	= "srfClose2BtnFoc";
		surface_disable	= "srfClose2BtnDis";
	}
	
	button btnDisassemble
	{
		x		= 61;
		y		= 283;
		width		= 89;
		height		= 25;

		surface_file 	= "MaterialDisassemble.srf";
		surface_up 	    = "srfNormalButtonUp";
		surface_down 	= "srfNormalButtonDown";
		surface_focus 	= "srfNormalButtonFocus";
		surface_disable	= "srfNormalButtonDown";
		text = "Desmontar";
	}
	
	button btnCloseDialog
	{
		x		= 175;
		y		= 283;
		width		= 89;
		height		= 25;

		surface_file 	= "MaterialDisassemble.srf";
		surface_up 	    = "srfNormalButtonUp";
		surface_down 	= "srfNormalButtonDown";
		surface_focus 	= "srfNormalButtonFocus";
		surface_disable	= "srfNormalButtonDown";
		text = "Cerrar";
	}
	
	flash flsDisassembleEffect
	{
		x		= 0;
		y		= 0;
		width		= 320;
		height		= 170;
		enabled		= false;
	}
}