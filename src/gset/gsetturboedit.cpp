
#include <iomanip>
#include <sstream>
#include <algorithm>

#include "gset/gsetturboedit.h"

using namespace std;
using namespace pugi;


namespace great
{

	t_gsetturboedit::t_gsetturboedit()
	{
		_set.insert(XMLKEY_TURBOEDIT);
	    _defaultPCLimit = 250.0;
	    _defaultLWLimit = 4.0;
	    _defaultLGLimit = 1.0;
	    _defaultLGRmsLimit = 2.0;
	    _defaultLengthGapLimit = 600;
	    _defaultLengthShortLimit = 1800;
	    _defaultMinPercent = 60.0;
	    _defaultMinMeanNprn = 4;
	    _defaultMaxMeanNamb = 3;
	}

	bool t_gsetturboedit::checkPC(double& pc_limit)
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("check_pc");
		
		string tmp = tmp_set.attribute("pc_limit").value();
		if (tmp.empty())  pc_limit = _defaultPCLimit;
		else              pc_limit=str2dbl(tmp);
		
		return  tmp_set.attribute("valid").as_bool();
	}

	bool t_gsetturboedit::checkLWLG(double& lw_limit, double& lg_limit, double& lg_rms_limit)
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("check_lwlg");

		string tmp = tmp_set.attribute("lw_limit").value();
		if (tmp.empty()) lw_limit = _defaultLWLimit;
		else             lw_limit = str2dbl(tmp);

		tmp = tmp_set.attribute("lg_limit").value();
		if (tmp.empty()) lg_limit = _defaultLGLimit;
		else             lg_limit = str2dbl(tmp);

		tmp = tmp_set.attribute("lg_rms_limit").value();
		if (tmp.empty()) lg_rms_limit = _defaultLGRmsLimit;
		else             lg_rms_limit = str2dbl(tmp);

		return  tmp_set.attribute("valid").as_bool();
	}



	int t_gsetturboedit::lengthGap()
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("length_gap");

		string tmp = tmp_set.attribute("gap_limit").value(); 

		if (tmp.empty())  return _defaultLengthGapLimit;
		else              return str2int(tmp);
	}

	int t_gsetturboedit::lengthShort()
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("length_short");

		string tmp = tmp_set.attribute("short_limit").value();

		if (tmp.empty())  return _defaultLengthShortLimit;
		else              return str2int(tmp);
	}

	bool t_gsetturboedit::statisticalThreshold(double& minPercent, int& minMeanNprn, int& maxMeanNamb)
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("statistical_threshold");

		string tmp = tmp_set.attribute("min_percent").value();
		if (tmp.empty())  minPercent = _defaultMinPercent;
		else              minPercent = str2dbl(tmp);

		tmp = tmp_set.attribute("min_mean_nprn").value();
		if (tmp.empty())  minMeanNprn = _defaultMinMeanNprn;
		else              minMeanNprn = str2int(tmp);

		tmp = tmp_set.attribute("max_mean_namb").value();
		if (tmp.empty())  maxMeanNamb = _defaultMaxMeanNamb;
		else              maxMeanNamb = str2int(tmp);

		return  tmp_set.attribute("valid").as_bool();
	}



	bool t_gsetturboedit::isEphemeris()
	{
		xml_node tmp_set = _doc.child(XMLKEY_ROOT).child(XMLKEY_TURBOEDIT).child("ephemeris");
		return  tmp_set.attribute("valid").as_bool();
	}

	void t_gsetturboedit::help()
	{
		
		cerr << "<turboedit>" << endl
			<< "  <ephemeris   valid=\"true\"  />" << endl
			<< "  <check_pc     pc_limit=\"250\"  valid=\"true\"  />    <!-- unit: m -->" << endl
			<< "  <check_lwlg   lw_limit=\"4\"  lg_limit=\"1\"  lg_rms_limit=\"2\" valid=\"true\" />  <!-- unit: cycle -->" << endl
			<< "  <length_gap   gap_limit=\"600\"    />     <!-- unit:s -->" << endl
			<< "  <length_short short_limit=\"1800\" />     <!-- unit:s -->" << endl
			<< "  <statistical_threshold    min_percent=\"60\"  min_mean_nprn=\"4\"  max_mean_namb=\"3\" valid=\"true\" />" << endl
			<< "</turboedit>" << endl
			<< endl;
		return;
	}

}