//---------------------------------------------------------------------------

#ifndef ButtonContainerConfH
#define ButtonContainerConfH
//---------------------------------------------------------------------------

#include <System.hpp>

namespace Json
{
	class Value;
}

class ButtonContainerConf
{
public:
	AnsiString backgroundImage;
	bool backgroundImageTransparent;
	int backgroundColor;
	/** Main and tray notifier containers: window shape follows the background bitmap
		(main window has to be borderless, tray notifier gets borderless with this option) */
	bool windowShapeFromBackground;
	
	ButtonContainerConf(void);

	bool operator==(const ButtonContainerConf& right) const {
		return (
			backgroundImage == right.backgroundImage &&
			backgroundImageTransparent == right.backgroundImageTransparent &&
			backgroundColor == right.backgroundColor &&
			windowShapeFromBackground == right.windowShapeFromBackground
		);
	}
	bool operator!=(const ButtonContainerConf& right) const {
    	return !(*this == right);
	}

	void FromJson(const Json::Value &jv);
	void ToJson(Json::Value &jv) const;
};

#endif
