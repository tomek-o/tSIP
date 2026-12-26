//---------------------------------------------------------------------------


#pragma hdrstop

#include "ButtonContainerConf.h"
#include <Graphics.hpp>
#include <json/json.h>

//---------------------------------------------------------------------------

#pragma package(smart_init)

ButtonContainerConf::ButtonContainerConf(void):
	backgroundImageTransparent(false),
	backgroundColor(clBtnFace),
	windowShapeFromBackground(false)
{
}


void ButtonContainerConf::FromJson(const Json::Value &jv)
{
	if (jv.type() != Json::objectValue)
		return;
	jv.getAString("backgroundImage", backgroundImage);
	jv.getBool("backgroundImageTransparent", backgroundImageTransparent);
	jv.getInt("backgroundColor", backgroundColor);
	jv.getBool("windowShapeFromBackground", windowShapeFromBackground);
}

void ButtonContainerConf::ToJson(Json::Value &jv) const
{
	jv = Json::Value(Json::objectValue);
	jv["backgroundImage"] = backgroundImage;
	jv["backgroundImageTransparent"] = backgroundImageTransparent;
	jv["backgroundColor"] = backgroundColor;
	jv["windowShapeFromBackground"] = windowShapeFromBackground;
}

