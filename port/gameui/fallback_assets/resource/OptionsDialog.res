"Resource/OptionsDialog.res"
{
	// the frame shell GameUI.dll built in code for COptionsDialog: a
	// movable frame titled "Options" with the caption close button, the
	// tab sheet and the OK/Cancel/Apply trio at the bottom right - the
	// layout the reference recording (t72) shows. The pages themselves
	// are Valve's own OptionsSub*.res files; coordinates are client-
	// area relative (below the caption strip).
	"OptionsDialog"
	{
		"ControlName"		"Frame"
		"fieldName"		"OptionsDialog"
		"xpos"		"0"
		"ypos"		"0"
		"wide"		"520"
		"tall"		"378"
		"autoResize"		"0"
		"pinCorner"		"0"
		"visible"		"1"
		"enabled"		"1"
		"tabPosition"		"0"

		"DialogSheet"
		{
			"ControlName"		"PropertySheet"
			"fieldName"		"DialogSheet"
			"xpos"		"2"
			"ypos"		"4"
			"wide"		"516"
			"tall"		"330"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"0"
		}

		"OKButton"
		{
			"ControlName"		"Button"
			"fieldName"		"OKButton"
			"xpos"		"308"
			"ypos"		"342"
			"wide"		"64"
			"tall"		"24"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"1"
			"labelText"		"#GameUI_OK"
			"textAlignment"		"center"
			"command"		"Close"
			"default"		"1"
		}

		"CancelButton"
		{
			"ControlName"		"Button"
			"fieldName"		"CancelButton"
			"xpos"		"378"
			"ypos"		"342"
			"wide"		"64"
			"tall"		"24"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"2"
			"labelText"		"#GameUI_Cancel"
			"textAlignment"		"center"
			"command"		"Close"
			"default"		"0"
		}

		"ApplyButton"
		{
			"ControlName"		"Button"
			"fieldName"		"ApplyButton"
			"xpos"		"448"
			"ypos"		"342"
			"wide"		"64"
			"tall"		"24"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"3"
			"labelText"		"#GameUI_Apply"
			"textAlignment"		"center"
			"command"		"apply"
			"default"		"0"
		}
	}
}
