/** ----------------------------------------------------------------------
*
* @verbatim
	History
	 -1.0 Guolong Feng  2020-03-20 created
  @endverbatim
* Copyright (c) 2020, Wuhan University. All rights reserved.
*
* @file		    gcfg_turboedit.h
* @brief		Turboedit
* @author       Guolong Feng, Wuhan University
* @date		    2020-03-20
*
*/

#include "gset/gcfg_turboedit.h"
#include "gproc/gexeturboedit.h"
#include <chrono>
#include <signal.h>

using namespace std;
using namespace gnut;
using namespace great;
using namespace std::chrono;

void catch_signal(int) { cout << "Program interrupted by Ctrl-C [SIGINT,2]\n"; }

// MAIN
// ----------
int main(int argc, char **argv)
{

	// Only to cout the Reminder here
	signal(SIGINT, catch_signal);

	// Get the arguments from the command line
	t_gcfg_turboedit gset;
	gset.app("GREAT/TURBOEDIT", "0.9.0", "$Rev: 2448 $", "(WHU-SGG GREAT)", __DATE__, __TIME__);
	gset.arg(argc, argv, true, false);

	// Creat and set the log file : turboedit.log
	t_glog glog;
	string log_filename = dynamic_cast<t_gsetout*>(&gset)->outputs("log");
	substitute(log_filename, "LOGRT", "great_turboedit", false);
	glog.verb(dynamic_cast<t_gsetout*>(&gset)->verb());
	glog.mask(log_filename);
	glog.cache_size(99);
	glog.tsys(t_gtime::GPS);
	glog.time_stamp(true);
	glog.compare(false);

	// CHECK INPUTS, leapsecond+rinexn+rinexo, Necessary data
	if (gset.input_size("rinexn") == 0 || gset.input_size("rinexo") == 0)
	{
		glog.comment(0, "main", "Error: incomplete input: rinexo + rinexn");
		return -1;
	}

	// CHECK SYS
	set<string> sys = dynamic_cast<t_gsetgen*>(&gset)->sys();
	if (sys.find("SBS") != sys.end() || sys.find("IRN") != sys.end())
	{
		glog.comment(0, "main", "Error: Only support: GRCEJ");
		return -1;
	}

	// gobs for the obs data
	// gnav for all the navigation data
	// gobj == for SPPFlt
	t_gallobs*        gobs = new t_gallobs();  gobs->glog(&glog); gobs->gset(&gset);
	t_gallnav*        gnav = new t_gallnav();  gnav->glog(&glog);
	t_gallobj*        gobj = new t_gallobj();  gobj->glog(&glog);
	t_gdata*         gdata = nullptr;
	
	t_gtime runepoch(t_gtime::GPS);
	t_gtime lstepoch(t_gtime::GPS);


	// SET OBJECTS == For SPP
	set<string>::const_iterator itOBJ;
	set<string> obj = dynamic_cast<t_gsetrec*>(&gset)->objects();
	for (itOBJ = obj.begin(); itOBJ != obj.end(); ++itOBJ) {
		string name = *itOBJ;
		shared_ptr<t_grec> rec = dynamic_cast<t_gsetrec*>(&gset)->grec(name, &glog);
		gobj->add(rec);
	}

	// DATA READING
	multimap<IFMT, string> inp = gset.inputs_all();
	multimap<IFMT, string>::const_iterator itINP = inp.begin();
	for (size_t i = 0; i < inp.size() && itINP != inp.end(); ++i, ++itINP)
	{
		// Get the file format/path, which will be used in decoder
		IFMT   ifmt(itINP->first);
		string path(itINP->second);
		string id("ID" + int2str(i));

		t_gio*    gio = nullptr;
		t_gcoder* gcoder = nullptr;


		if (ifmt == RINEXO_INP)          { gdata = gobs; gcoder = new t_rinexo(&gset, "", 4096); }
		else if (ifmt == RINEXN_INP)     { gdata = gnav; gcoder = new t_rinexn(&gset, "", 4096); }
		else {
			glog.comment(0, "main", "Error: unrecognized format " + int2str(ifmt));
			gdata = 0;
		}

		// Check the file path
		if (path.substr(0, 7) != "file://") {
			glog.comment(0, "main", "path is not file (skipped)!");
			continue;
		}

		// READ DATA FROM FILE
		if (gcoder) {

			// prepare gio for the file
			gio = new t_gfile;
			gio->glog(&glog);
			gio->path(path);

			// Put the file into gcoder
			gcoder->clear();
			gcoder->path(path);
			gcoder->glog(&glog);
			// Put the data container into gcoder
			gcoder->add_data(id, gdata);
			gcoder->add_data("OBJ", gobj);  // For SPP
			// Put the gcoder into the gio
			// Note, gcoder contain the gdata and gio contain the gcoder
			gio->coder(gcoder);

			runepoch = t_gtime::current_time(t_gtime::GPS);
			// Read the data from file here
			gio->run_read();
			lstepoch = t_gtime::current_time(t_gtime::GPS);
			// Write the information of reading process to log file
			glog.comment(0, "main", "READ: " + path + " time: "
				+ dbl2str(lstepoch.diff(runepoch)) + " sec");
			delete gio; gio = NULL;
			delete gcoder; gcoder = NULL;
		}
	}

	// set antennas for satllites (must be before PCV assigning) For SPP
	t_gtime beg = dynamic_cast<t_gsetgen*>(&gset)->beg();
	gobj->read_satinfo(beg);


	// turboedit process initialization
	t_gexeturboedit*   vgturboedit;
	vgturboedit = new t_gexeturboedit(&gset, &glog, gobs, gnav);
	vgturboedit->setOBJ(gobj);

	// Prepare site list from gset
	set<string> sites = dynamic_cast<t_gsetgen*>(&gset)->recs();
	// Turboedit PROCESSING - loop over sites from settings
	for (set<string>::iterator it = sites.begin(); it != sites.end(); ++it)
	{
		string site = *it;

		glog.comment(0, "main", "-----------------------------------------------");
		glog.comment(0, "main", "Run Turboedit at " + site);
		cerr << "Run Turboedit at " + site << endl;


		if (gobs->isSite(site) == false)
		{
			glog.comment(1, "main", site + " observations not found!");
			continue;
		}

		if (gobs->beg_obs(site) == LAST_TIME ||
			gobs->end_obs(site) == FIRST_TIME ||
			site.empty())
		{
			glog.comment(0, "main", "Time duration : " + gobs->beg_obs(site).str_ymdhms()
			             + " -- " + gobs->end_obs(site).str_ymdhms());
			glog.comment(0, "main", "No site/data for processing!");
			continue;
		}

		runepoch = t_gtime::current_time(t_gtime::GPS);

		if (vgturboedit->ProcessBatch(site))
		{
			glog.comment(0, "main", "Normal End!");
			cerr << "Normal End!" << endl;
		}
		else
		{
			glog.comment(0, "main", "ERROR: Check in log file!");
			cerr << "ERROR: Check in log file!" << endl;
		}

		lstepoch = t_gtime::current_time(t_gtime::GPS);
		
		// Write finished log
		glog.comment(0, "main", site + " processing finished : duration  "
			+ dbl2str(lstepoch.diff(runepoch)) + " sec");

	}

	if (vgturboedit) { delete vgturboedit; vgturboedit = nullptr; }
	if (gobs)        { delete gobs; gobs = nullptr; }
	if (gnav)        { delete gnav; gnav = nullptr; }
	if (gobj)        { delete gobj; gobj = nullptr; }
}
