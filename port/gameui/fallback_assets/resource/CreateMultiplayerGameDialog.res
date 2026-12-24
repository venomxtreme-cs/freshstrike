"Resource/CreateMultiplayerGameDialog.res"
{
	// the frame shell GameUI.dll built in code for
	// CCreateMultiplayerGameDialog: a movable frame with the title,
	// the caption close button, the tab sheet and the Start/Cancel
	// pair - everything else in the dialog is Valve's own .res.
	// Coordinates are client-area relative (below the caption strip).
	"DialogFrame"
	{
		"ControlName"		"Frame"
		"fieldName"		"DialogFrame"
		"xpos"		"0"
		"ypos"		"0"
		"wide"		"440"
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
			"wide"		"426"
			"tall"		"290"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"0"
		}

		"StartButton"
		{
			"ControlName"		"Button"
			"fieldName"		"StartButton"
			"xpos"		"264"
			"ypos"		"300"
			"wide"		"76"
			"tall"		"24"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"1"
			"labelText"		"Start"
			"textAlignment"		"center"
			"command"		"start"
			"default"		"0"
		}

		"CancelButton"
		{
			"ControlName"		"Button"
			"fieldName"		"CancelButton"
			"xpos"		"346"
			"ypos"		"300"
			"wide"		"76"
			"tall"		"24"
			"autoResize"		"0"
			"pinCorner"		"0"
			"visible"		"1"
			"enabled"		"1"
			"tabPosition"		"2"
			"labelText"		"Cancel"
			"textAlignment"		"center"
			"command"		"Close"
			"default"		"0"
		}
	}
}
