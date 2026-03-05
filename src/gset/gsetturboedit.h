/**
*
* The format :
* @verbatim
  <turboedit>
    <ephemeris    valid="true"  />
    <check_pc     pc_limit="250"  valid="true"  />    <!-- unit: m -->
    <check_lwlg   lw_limit="4"  lg_limit="1"  lg_rms_limit="2" valid="true" />    <!-- unit: cycle -->
    <length_gap   gap_limit="600"    />     <!-- unit:s -->
    <length_short short_limit="1800" />     <!-- unit:s -->
    <statistical_threshold    min_percent="60"  min_mean_nprn="4"  max_mean_namb="3" valid="true" />
  </turboedit>
* @endverbatim
*
* @verbatim
	History
	 -1.0 Guolong Feng	 2020-03-23  creat the file.
  @endverbatim
* Copyright (c) 2020, Wuhan University. All rights reserved.
*
* @file			gsetturboedit.h
* @brief		turboedit set 
* @author       Guolong Feng, Wuhan University
* @version		1.0.0
* @date			2020-03-23
*
*/

#ifndef GSETTURBOEDIT_H
#define GSETTURBOEDIT_H

#define XMLKEY_TURBOEDIT             "turboedit"

#include <map>
#include <string>
#include <iostream>

#include "gset/gsetbase.h"
#include "gutils/ExportBase.h"

using namespace std;
using namespace gnut;

namespace great
{


	class t_gsetturboedit : public virtual t_gsetbase
	{
	public:
		/** @brief default constructor. */
		t_gsetturboedit();

		/** @brief default destructor. */
		virtual ~t_gsetturboedit() {};

		/** @brief settings help. */
		void help();


		bool checkPC(double& pc_limit);

		bool checkLWLG(double& lw_limit, double& lg_limit, double& lg_rms_limit);
		
		bool statisticalThreshold(double& minPercent, int& minMeanNprn, int& maxMeanNamb);

		bool isEphemeris();
		int lengthGap();

		int lengthShort();

	protected:
		
		double _defaultPCLimit;
		double _defaultLWLimit;
		double _defaultLGLimit;
		double _defaultLGRmsLimit;
		int    _defaultLengthGapLimit;
		int    _defaultLengthShortLimit;
		double _defaultMinPercent;
		int    _defaultMinMeanNprn;
		int    _defaultMaxMeanNamb;

	};
}
#endif // !SETTURBOEDIT_H
