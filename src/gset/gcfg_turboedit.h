/**
*
* @verbatim
	History
	 -1.0 Guolong Feng  2020-03-20 created
  @endverbatim
* Copyright (c) 2020, Wuhan University. All rights reserved.
*
* @file		    gcfg_turboedit.h
* @brief		setting class for turboedit
* @author       Guolong Feng, Wuhan University
* @date		    2020-03-20
*
*/
#ifndef GCFG_TURBOEDIT_H
#define GCFG_TURBOEDIT_H

#include "gset/gsetbase.h"
#include "gset/gsetgen.h"
#include "gset/gsetinp.h"
#include "gset/gsetout.h"
#include "gset/gsetrec.h"
#include "gset/gsetgnss.h"
#include "gset/gsetproc.h"
#include "gset/gsetflt.h"
#include "gset/gsetturboedit.h"

#include "gall/gallobs.h"
#include "gall/gallnav.h"

#include "gcoders/rinexo.h"
#include "gcoders/rinexn.h"

#include "gio/gfile.h"

using namespace std;
using namespace pugi;
using namespace gnut;
namespace great
{
	class  t_gcfg_turboedit :
		virtual	public t_gsetbase,
		public t_gsetgen,
		public t_gsetinp,
		public t_gsetrec,		
		public t_gsetgnss,
		public t_gsetproc,
		public t_gsetout,
		public t_gsetflt,
		public t_gsetturboedit
	{

	public:
		t_gcfg_turboedit();
		~t_gcfg_turboedit();

		void check();                                 // settings check
		void help();                                  // settings help

	protected:
	private:

	};

} // namespace

#endif