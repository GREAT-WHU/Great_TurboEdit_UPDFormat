
#include <iomanip>
#include <sstream>

#include "gcfg_turboedit.h"
using namespace std;
using namespace pugi;
using namespace gnut;

namespace great
{
	// Constructor
	// ----------
	t_gcfg_turboedit::t_gcfg_turboedit():
		t_gsetbase(),
		t_gsetgen(),
		t_gsetinp(),
		t_gsetproc(),
		t_gsetgnss(),
		t_gsetrec(),
		t_gsetout(),
		t_gsetflt(),
		t_gsetturboedit()
	{
		_IFMT_supported.insert(RINEXN_INP);
		_IFMT_supported.insert(RINEXO_INP);

		_OFMT_supported.insert(AMBFLAG_OUT);
	}


	// Destructor
	// ----------
	t_gcfg_turboedit::~t_gcfg_turboedit()
	{}

	// settings check
	// ----------
	void t_gcfg_turboedit::check()
	{
		t_gsetgen::check();
		t_gsetinp::check();
		t_gsetproc::check();
		t_gsetrec::check();
		t_gsetgnss::check();
	}

	// settings help
	// ----------
	void t_gcfg_turboedit::help()
	{
		t_gsetbase::help_header();
		t_gsetgen::help();
		t_gsetinp::help();
		t_gsetgnss::help();
		t_gsetproc::help();
		t_gsetrec::help();
		t_gsetturboedit::help();
		t_gsetbase::help_footer();
		
	}

} // namespace
