#ifndef GINFOLOG_H
#define GINFOLOG_H

#include "gio/glog.h"
#include "gutils/ExportBase.h"
/*
	ERROR 0 : error information
	NOTE  0 : important note information
	WARN  0 : important warnning information
	WARN  1 : warnning information that not important
	NOTE  2 :
*/

#define LV1 "ERROR  "
#define LV2 "WANNING"
#define LV3 "NOTE   "
#define LV4 "OUTPUT "

namespace gnut
{
	enum class LOG_LV { LOG_ERROR, LOG_WARN, LOG_NOTE, LOG_OUTPUT, LOG_DEF};

	void   write_log(t_glog* log, const LOG_LV& LV, const string& class_id, const string& function_id, const string& description);

	void   write_log(t_glog* log, int l, string description);
	void   write_log(t_glog* log, int l, string ID, string description);

	void   writeLogInfo(t_glog* log, int l, string description);
	void   writeLogInfo(t_glog* log, int l, string ID, string description);

	void   write_log_info(t_glog* log, int l, string description);
	void   write_log_info(t_glog* log, int l, string ID, string description);



}
#endif // !GINFOLOG_H
