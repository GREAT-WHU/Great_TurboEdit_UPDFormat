/**
* Some tools for string
* @verbatim
	History
	 -1.0 jdhuang	 2019-04-07 creat the file.
  @endverbatim
* Copyright (c) 2018, Wuhan University. All rights reserved.
*
* @file			gsetpars.h
* @brief		set pars from XML
* @mainpage     C++ version Panda, Fortran version program modification
* @author       jdhuang, Wuhan University
* @version		1.0.0
* @date			2019-04-07
*
*/

#include <string>
#include <vector>
#include <set>
#include "gutils/ExportBase.h"
using namespace std;

namespace great
{
	std::string trim(std::string s);
	std::string clean(std::string s);
	void split(const std::string& s, std::string delim, std::vector< std::string >& ret);
	
	std::string set2str(std::set<std::string> &s);
	std::string str2upper(const std::string& str);
	std::string str2lower(const std::string& str);
	std::string str2lower(const std::string& str);
	std::string do_fraction(long double value, int digits);
	std::string format(const char* fmt, ...);

	// È¥³ý¶àÓà¿Õ¸ñ
	std::string remove_surplus_spaces(const std::string& src);

}
