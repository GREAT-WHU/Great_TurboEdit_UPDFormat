#include "gproc/gexeturboedit.h"

namespace great
{

	t_gturbo_data::t_gturbo_data(double flag)
	{
		iflag = flag;
		elev = 0.0;
	}

	t_gexeturboedit::t_gexeturboedit(t_gsetbase* set, t_glog* log, t_gallobs* gobs, t_gallnav* gnav) :
		_set(set),
		_log(log),
		_allobs(gobs),
		_allnav(gnav),
		_allobj(nullptr),
	    _all_ambflag(nullptr)
	{
		// Global settings
		_beg_time = dynamic_cast<t_gsetgen*>(set)->beg();
		_end_time = dynamic_cast<t_gsetgen*>(set)->end();
		_sys_list = dynamic_cast<t_gsetgen*>(set)->sys();
		_site_list = dynamic_cast<t_gsetgen*>(set)->recs();
		_intv = dynamic_cast<t_gsetgen*>(set)->sampling();
		_nepoch = floor((_end_time - _beg_time) / _intv) + 1;

		// turboedit settings
		_site_kinematic = dynamic_cast<t_gsetproc*>(_set)->pos_kin();
		_min_elev = dynamic_cast<t_gsetproc*>(_set)->minimum_elev();
		_check_pc = dynamic_cast<t_gsetturboedit*>(_set)->checkPC(_pc_limit);
		_check_lwlg = dynamic_cast<t_gsetturboedit*>(_set)->checkLWLG(_lw_limit, _lg_limit, _lg_rms_limit);

		_length_gap = dynamic_cast<t_gsetturboedit*>(_set)->lengthGap();
		_length_short = dynamic_cast<t_gsetturboedit*>(_set)->lengthShort();
		_check_net = dynamic_cast<t_gsetturboedit*>(_set)->statisticalThreshold(_min_percent, _min_mean_nprn, _max_mean_namb);

		_ephemeris = dynamic_cast<t_gsetturboedit*>(_set)->isEphemeris();
		
		// set sat list from xml files and get process band
		std::set<string> sat_temp;
		for (auto it : _sys_list)
		{
			GSYS gsys = t_gsys::str2gsys(it);
			sat_temp = dynamic_cast<t_gsetgnss*>(set)->sat(gsys);
			_sat_list.insert(sat_temp.begin(), sat_temp.end());
			_proc_band[gsys] = dynamic_cast<t_gsetgnss*>(_set)->band(gsys);
		}
		// if ephemeris are input data, remove sat if corresponding ephemeris is invalid
		if (_ephemeris)
		{
			// clean invalid/duplicate NAV messages
			// set glonass frequency id
			_allnav->clean_invalid();
			_allnav->clean_duplicit();
			_glonass_freq_id = _allnav->glo_freq_num();
			// renew satlist according brdm files
			std::set<string> sat_xml = _sat_list;
			_sat_list.clear();
			sat_temp = _allnav->satellites();
			set_intersection(sat_xml.begin(), sat_xml.end(), sat_temp.begin(), sat_temp.end(),
				inserter(_sat_list, _sat_list.begin()));
		}
		else
		{
			_min_elev = 0.0;
		}

		// get site coordinates from XML/rinex O files
		for (auto it : _site_list)
		{
			_site_crds[it] = dynamic_cast<t_gsetrec*>(_set)->get_crd_xyz(it);
			if (_site_crds[it].zero())
			{
				_site_crds[it] = _allobs->getsitecrd(it);
			}
		}

		// output control infomation
		_outputControlInfo();
		
		_newAmbflag();

		// initial ambflg and sppflt(if need)
		if (_all_ambflag) { delete _all_ambflag; _all_ambflag = nullptr; }
		_all_ambflag = new t_gallambflag(t_gdata::AMBFLAG);

		if (_site_kinematic)
		{
			for (unsigned int i = 0; i < _sppflt.size(); ++i)
			{
				if (_sppflt[i]) { delete _sppflt[i]; _sppflt[i] = nullptr; }
			}
		}
		
	}

	t_gexeturboedit::~t_gexeturboedit()
	{
		if (_all_ambflag)
		{
			delete _all_ambflag;
			_all_ambflag = nullptr;
		}

		for (unsigned int i = 0; i < _sppflt.size(); ++i) 
		{ 
			if (_sppflt[i]) { delete _sppflt[i]; _sppflt[i] = nullptr; }
		}
	}

	bool t_gexeturboedit::ProcessBatch(string site)
	{
		_crt_site = site;
		// Check Time Duration
		if (_beg_time > _end_time)
		{
			_log->comment(1, _crt_site, "Error in time settings : beg time > end time !");
			_log->comment(1, _crt_site, "The beg time is : " + _beg_time.str_ymdhms());
			_log->comment(1, _crt_site, "The end time is : " + _end_time.str_ymdhms());
			return false;
		}

		_log->comment(1, _crt_site, " --- Start TURBOEDIT --- ");

		// For Kinematic Stations
		if (_site_kinematic)
		{
			cerr << " --- Kinematic SPP With Kalman Fliter --- " << endl;
			if (!_kinematicSPP(_crt_site)) return false;
		}

		// Init turboEdit Information for each site
		cerr << " --- Init Turboedit Information --- " << endl;
		_initTurboInfo();

		//  Basic check
		cerr << " --- Basic Check --- " << endl;
		_turboBasicCheck(_crt_site);
		
		// Remove short piece and flag gap
		cerr << " --- Remove Short --- " << endl;
		_log->comment(1, _crt_site, " --- First remove short --- ");
		for (auto sat : _sat_list)
		{
			_log->comment(1, _crt_site, "## remove short for satellite, " + sat);
			while (true)
			{
				if (!_removeShort(_length_short / 2.0, sat)) break;
			}
		}

		// check_lwlg check WN and LG for all satellites
		if (_check_lwlg)
		{
			cerr << " --- Turboedit Check --- " << endl;
			_log->comment(1, _crt_site, " --- check WN and LG for all satellites --- ");
			for (auto sat : _sat_list)
			{
				_log->comment(1, _crt_site, "## turboedit for satellite " + sat);
				_checkLWLG(sat);
			}
		

			// remove short piece and flag gap after turboedit check
			cerr << " --- Remove Short --- " << endl;
			_log->comment(1, _crt_site, " --- Second remove short --- ");
			for (auto sat : _sat_list)
			{
				_log->comment(1, _crt_site, "## remove short for satellite, " + sat);
				while (true)
				{
					if (!_removeShort(_length_short / 2.0, sat)) break;
				}
			}
		}

		// make the decision whether the staion is usable and write the report
		// in case there are two many ambiguities, try to remove some of the short pieces by incresing `ength_short`		
		string decision = "";
		int new_length_short = _length_short;
		while (new_length_short < 7200)
		{
			cerr << " --- Print Process Report --- " << endl;
			_printProcReport(_crt_site, decision);

			if (decision != "BAD too many AMBs") break;
			
			cerr << " --- Remove Short --- " << endl;
			new_length_short *= 1.2;
			_log->comment(1, _crt_site, "Too many ambiguities and try to remove some short piece. short_length="
				+ dbl2str(new_length_short));

			for (auto sat : _sat_list)
			{
				_log->comment(1, _crt_site, "## remove short for satellite, " + sat);
				while (true)
				{
					if (!_removeShort(new_length_short, sat)) break;
				}
			}
		}

		// set log-files
		transform(site.begin(), site.end(), site.begin(), ::tolower);
		cerr << " --- Set Single Ambflag --- " << endl;
		if (!_setSingleAmbflag(site)) return false;

		// write log-files
		cerr << " --- Encoder Product: " + site + " --- " << endl;
		if (!_encoderProduct(site)) return false;

		return true;
	}

	void  t_gexeturboedit::_outputControlInfo()
	{
		stringstream str2;
		_log->comment(0, "NOTE", "***********************************************");
		_log->comment(0, "NOTE", "+++  Control Parameters from XML file  +++");
		_log->comment(0, "NOTE", "StartTime    : " + _beg_time.str_ymdhms());
		_log->comment(0, "NOTE", "EndTime      : " + _end_time.str_ymdhms());
		// Interval
		str2 << left << setw(3) << _intv;
		_log->comment(0, "NOTE", "Interval     :  " + str2.str());
		// SYS
		str2.str("");
		for (auto sys : _sys_list)  str2 << sys + "  ";
		_log->comment(0, "NOTE", "System Select:  " + str2.str());
		// Kin/Eph
		_log->comment(0, "NOTE", "Kinematic    :  " + bl2str(_site_kinematic));
		_log->comment(0, "NOTE", "Use ephemeris:  " + bl2str(_ephemeris));
		if (_ephemeris)
		{
			str2.str("  ");
			vector<string> inp = dynamic_cast<t_gsetinp*>(_set)->inputs("rinexn");
			for (auto iter : inp)  str2 << iter << "  ";
			_log->comment(0, "NOTE", "Ephemeris is :  " + str2.str());
		}

		// PC
		_log->comment(0, "NOTE", "Check PC     :  " + bl2str(_check_pc));		
		if (_check_pc)
		{
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _pc_limit;
			_log->comment(0, "NOTE", "PCLimitation :  " + str2.str() + " meters");
		}

	    // lwlg
        _log->comment(0, "NOTE", "TurboEdit    :  " + bl2str(_check_lwlg));
		if (_check_lwlg)
		{
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _lw_limit;
			_log->comment(0, "NOTE", "LWLimitation :  " + str2.str() + " cycles");
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _lg_limit;
			_log->comment(0, "NOTE", "LGLimitation :  " + str2.str() + " cycles");
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _lg_rms_limit;
			_log->comment(0, "NOTE", "LGrmslimit   :  " + str2.str() + " cycles");
		}
		

		// other infomation
		str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _length_short;
		_log->comment(0, "NOTE", "ShortLength  :  " + str2.str() + " seconds ");
		str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _length_gap;
		_log->comment(0, "NOTE", "GapLength    :  " + str2.str() + " seconds ");
		str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _min_elev;
		_log->comment(0, "NOTE", "CutoffElevat :  " + str2.str() + " degrees ");
		if (_check_net)
		{
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _max_mean_namb;
			_log->comment(0, "NOTE", "MaxMeanAmbs  :  " + str2.str());
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _min_percent;
			_log->comment(0, "NOTE", "MinPercent>4 :  " + str2.str() + " %");
			str2.str(""); str2 << fixed << left << setw(6) << setprecision(1) << _min_mean_nprn;
			_log->comment(0, "NOTE", "MinMeanPrns  :  " + str2.str());
		}  

	}

	void t_gexeturboedit::_initTurboInfo()
	{
		// re-initialize _turbo_data/_last_epo
		int iepo;
		int flag = _setFlag(0, "NODATA");
		for (auto sat : _sat_list)
		{
			_turbo_data[sat].clear();
			_turbo_data[sat].push_back(t_gturbo_data(flag));   // no use !!!!
			for (iepo = 1; iepo <= _nepoch; iepo++)
			{
				_turbo_data[sat].push_back(t_gturbo_data(flag));
				_turbo_data[sat][iepo].obs[1] = 0.0;    // geometry-free combination  cycle
				_turbo_data[sat][iepo].obs[2] = 0.0;    // Melbourne-Wuebenna combination cycle
				_turbo_data[sat][iepo].obs[3] = 0.0;    // ionosphere-free combination for phase cycle
				_turbo_data[sat][iepo].obs[4] = 0.0;    // ionosphere-free combination for range m
				_turbo_data[sat][iepo].obs[5] = 0.0;    // residuals of geometry-free combination
				_turbo_data[sat][iepo].obs[6] = 999.0;  // sigma of geometry-free combination
			}
			// init last valid epoch for every satellite
			_last_epo[sat] = 0;
		}
		// re-initialize _turbo_time
		_turbo_time.clear();
		_turbo_time.push_back(0);    // no use!!!!!
		t_gtime t = _beg_time;
		while (t <= _end_time)
		{
			_turbo_time.push_back(t);
			t = t + _intv;
		}

		_log->comment(1, _crt_site, "Turboedit Information Initialization Success!");
	}

	bool t_gexeturboedit::_kinematicSPP(string site)
	{
		_sppflt.push_back(0);
		int idx = _sppflt.size() - 1;
		_sppflt[idx] = new t_gsppflt(site, _set);
		_sppflt[idx]->setDAT(_allobs, _allnav);
		_sppflt[idx]->setOBJ(_allobj);
		if (_sppflt[idx]->processBatch(_beg_time, _end_time) < 0)
		{
			_log->comment(1, _crt_site, "Kinematic SPPFlt Fail!");
			return false;
		}
		return true;
	}

	void t_gexeturboedit::_turboBasicCheck(string site)
	{
		_crt_time = _beg_time;
		_crt_epo = 1;
		int flag_tmp;
		while (_crt_time <= _end_time)
		{	
			cerr << _crt_time.str_ymdhms() << endl;

			/* get observation */
			vector<t_gsatdata> crt_obs = _allobs->obs(site, _crt_time);

			// loop observations
			for (auto &it_obs : crt_obs)
			{
				string sat = it_obs.sat();
				GSYS sys = it_obs.gsys();

				// exclude sats not in _sat_list
				if (_sat_list.find(sat) == _sat_list.end()) continue;

				// with data, set its flag to good at first
				_turbo_data[sat][_crt_epo].iflag = DATAFLAG::GOOD;

				// set glonass Frequency ID
				if (sat.substr(0, 1) == "R")
				{
					it_obs.channel(_glonass_freq_id[sat]);
				}

				//Todo
				//check wether after shadow for GPS of BlockType II / IIA

				//does not have full data
				if (!_checkObsValid(it_obs))
				{
					flag_tmp = _turbo_data[sat][_crt_epo].iflag;
					_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "NO4");
					_log->comment(2, _crt_site, sat + " lack of full data at Epoch " + int2str(_crt_epo));
					continue;
				}
				
				//combine observations
				if (!_combineObservation(it_obs)) continue;

				// elevation, and ionosphere range residuals
				if (_ephemeris)
				{
					double distance, elev, sat_clk;
					if (!_getElevation(site, sat, distance, elev, sat_clk))
					{
						flag_tmp = _turbo_data[sat][_crt_epo].iflag;
						_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "NOBRD");
						continue;
					}

					_turbo_data[sat][_crt_epo].obs[4] -= (distance - sat_clk);
					_turbo_data[sat][_crt_epo].elev = elev;

					if (elev < _min_elev)
					{
						flag_tmp = _turbo_data[sat][_crt_epo].iflag;
						_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "LOWELE");
						_log->comment(2, _crt_site, sat + " has low elevation = " + dbl2str(elev)
							+ " at Epoch " + int2str(_crt_epo));
						continue;
					}
				}

				//check widelane and ionosphere for detecting large cycle slips
				_checkLargeCycleSlips(sat);
		
				// check loss-of-lock indicator
				if (it_obs.getlli(_phase_obstype[sys][0]) >= 1 ||
					it_obs.getlli(_phase_obstype[sys][1]) >= 1)
				{
					flag_tmp = _turbo_data[sat][_crt_epo].iflag;
					_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "LLI");
					_log->comment(2, _crt_site, "Exist loss-of-lock For " + sat +
						" in Epoch " + int2str(_crt_epo));
				}

			}

			// check range
			if (_ephemeris && _check_pc) _checkRange();

			// Update time & epoch
			_crt_time = _crt_time + _intv;
			_crt_epo = floor((_crt_time - _beg_time) / _intv) + 1;
		}
	}

	bool t_gexeturboedit::_checkObsValid(t_gobsgnss& obsdata)
	{
		GSYS sys = obsdata.gsys();

		_range_obstype[sys].clear();
		_phase_obstype[sys].clear();

		_range_obstype[sys].push_back(obsdata.select_range(_proc_band[sys][0]));
		_range_obstype[sys].push_back(obsdata.select_range(_proc_band[sys][1]));
		_phase_obstype[sys].push_back(obsdata.select_phase(_proc_band[sys][0]));
		_phase_obstype[sys].push_back(obsdata.select_phase(_proc_band[sys][1]));

		double obsP1 = 0.0, obsP2 = 0.0;
		double obsL1 = 0.0, obsL2 = 0.0;

		obsP1 = obsdata.getobs(_range_obstype[sys][0]);
		obsL1 = obsdata.getobs(_phase_obstype[sys][0]);
		obsP2 = obsdata.getobs(_range_obstype[sys][1]);
		obsL2 = obsdata.getobs(_phase_obstype[sys][1]);

		if (_check_lwlg)
		{
			if (double_eq(obsP2, 0.0) || double_eq(obsL2, 0.0) || 
				double_eq(obsP1, 0.0) || double_eq(obsL1, 0.0))
			{
				return false;
			}
		}

		return true;
	}

	bool t_gexeturboedit::_combineObservation(t_gobsgnss& obsdata)
	{
		GSYS sys = obsdata.gsys();

		string sat = obsdata.sat();

		if (_check_lwlg)
		{
			t_gobs obsL1, obsL2, obsP1, obsP2;
			obsL1 = t_gobs(_phase_obstype[sys][0]);
			obsL2 = t_gobs(_phase_obstype[sys][1]);
			obsP1 = t_gobs(_range_obstype[sys][0]);
			obsP2 = t_gobs(_range_obstype[sys][1]);
			_turbo_data[sat][_crt_epo].obs[1] = obsdata.L4_cycle(obsL1, obsL2);                 // Geometry-free combination [cycle]
			_turbo_data[sat][_crt_epo].obs[2] = obsdata.MW_cycle(obsL1, obsL2, obsP1, obsP2);   // MW combination [cycle]
			_turbo_data[sat][_crt_epo].obs[3] = obsdata.L3_cycle(obsL1, obsL2);                 // LC combination [cycle]
			_turbo_data[sat][_crt_epo].obs[4] = obsdata.P3(obsP1, obsP2);                       // PC combination [m]

		}
		else
		{
			_log->comment(2, _crt_site, "Unrecognized Combination Type in _combineObservation.");
			return false;
		}

		return true;
	}

	bool t_gexeturboedit::_getElevation(string site, string sat, double& distance, double& elev, double& sat_clk)
	{
		bool valid = false;
		double sat_crd[3];
		t_gtriple sat_crd_triple, site_sat_vector;

		double delay = 0.0;
		t_gtime sat_time;
		shared_ptr<t_geph> geph;
		while (true)
		{
			sat_time = _crt_time - delay;
			geph = _allnav->find(sat, sat_time, false);  // add false to not mind healthy status, test by glfeng
			// no broadcast ephemeris
			if (!geph) break;
			// invalid broadcast ephemeris
			if (fabs(sat_time.diff(geph->epoch()) / 3600.0) > 4.0) break;

			// can't get sat_crd from broadcast ephemeris
			if (geph->pos(sat_time, sat_crd, NULL, NULL, false) < 0 ) break; // add false to not mind healthy status, test by glfeng

			sat_crd_triple = t_gtriple(sat_crd);
			// for kinematic 
			if (_site_kinematic)
			{
				_site_crds[site] = _sppflt.back()->getCrd(_crt_time);
			}

			site_sat_vector = sat_crd_triple - _site_crds[site];
			distance = site_sat_vector.norm();

			if (abs(distance / CLIGHT - delay) < 1E-9)
			{
				valid = true;
				break;
			}

			delay = distance / CLIGHT;
		}

		// Compute elevation & sat clks
		if (valid)
		{

			if (geph->clk(sat_time, &sat_clk, NULL, NULL, false) >= 0) // add false to not mind healthy status, test by glfeng
			{
				sat_clk *= CLIGHT;
				
				elev = (_site_crds[site][0] * site_sat_vector[0] + _site_crds[site][1] * site_sat_vector[1]
					+ _site_crds[site][2] * site_sat_vector[2]) / _site_crds[site].norm() / distance;
				elev = 90.0 - acos(elev) * 180.0 / G_PI;
				
				return true;
			}
		}

		distance = 0.0; sat_clk = 0.0, elev = 0.0;
		_log->comment(2, _crt_site, sat + " lack of suitable broadcast ephemeris at Time " + _crt_time.str_ymdhms());
		return false;
	}

	void t_gexeturboedit::_checkLargeCycleSlips(string sat)
	{
		// check widelane and ionosphere for detecting large cycle slips
		if (_last_epo[sat] >= 1)
		{
			int flag_tmp;

			double dummy;
			if (_check_lwlg)
			{
				// ionosphere check [cycle]
				dummy = fabs(_turbo_data[sat][_crt_epo].obs[1] - _turbo_data[sat][_last_epo[sat]].obs[1])
					/ _crt_time.diff(_turbo_time[_last_epo[sat]]);
				if (_turbo_data[sat][_crt_epo].elev < 45.0)
				{
					dummy *= sin(_turbo_data[sat][_crt_epo].elev / 180.0 * G_PI);
				}
				if (dummy > _lg_limit * 5.0)
				{
					flag_tmp = _turbo_data[sat][_crt_epo].iflag;
					_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "LGJUMP");
					_log->comment(1, _crt_site, "Bad Ionosphere at Epoch " + int2str(_crt_epo) + " for "
						+ sat + ", its residuals and ele: " + dbl2str(dummy) + "  " +
						dbl2str(_turbo_data[sat][_crt_epo].elev));
				}

				// widelane check [cycle]
				dummy = fabs(_turbo_data[sat][_crt_epo].obs[2] - _turbo_data[sat][_last_epo[sat]].obs[2]);
				if (dummy > _lw_limit * 5.0)
				{
					flag_tmp = _turbo_data[sat][_crt_epo].iflag;
					_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "LWJUMP");
					_log->comment(1, _crt_site, "Bad Widelane at Epoch " + int2str(_crt_epo) + " for "
						+ sat + ", it residuals : " + dbl2str(dummy));
				}
			}
		}
		_last_epo[sat] = _crt_epo;
	}

	void t_gexeturboedit::_checkRange()
	{		
		vector<double> pc_res;
		vector<string> useful_sats;
		for (auto it_sat : _sat_list)
		{
			if (!_isTrue(_turbo_data[it_sat][_crt_epo].iflag, "OK")) continue;
			pc_res.push_back(_turbo_data[it_sat][_crt_epo].obs[4]);
			useful_sats.push_back(it_sat);
		}

		int flag_tmp;
		if (pc_res.size() == 1 || (pc_res.size() == 2 && fabs(pc_res[0] - pc_res[1]) > 40.0))
		{
			for (auto sat : useful_sats)
			{
				flag_tmp = _turbo_data[sat][_crt_epo].iflag;
				_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "PCBAD");
			}
			return;
		}

		double mean = 0.0;
		double sig = 0.0;
		vector<double> res_tmp;

		for (auto it : pc_res) { mean += it; }
		mean /= pc_res.size();

		for (auto it : pc_res)
		{
			sig += pow(it - mean, 2);
			res_tmp.push_back(fabs(it - mean));
		}
		sig = sqrt(sig / (pc_res.size() - 1));

		double sig1 = 2000;
		double mean1 = 0.0;
		bool isFound = true;
		set<string> bad_sats;
		while (isFound && sig1 > 1000 && pc_res.size() >= 3)
		{
			// find out the max.residial
			auto maxRes = max_element(res_tmp.begin(), res_tmp.end());
			int maxPos = distance(res_tmp.begin(), maxRes);
			double MaxValue = pc_res[maxPos];

			// get mean and sigma after removal of the largest residual.
			mean1 = 0.0;
			sig1 = 0.0;
			res_tmp.clear();

			for (auto it : pc_res)
			{
				if (double_eq(it, MaxValue)) continue;
				mean1 += it / (pc_res.size() - 1);
			}

			for (auto it : pc_res)
			{
				if (double_eq(it, MaxValue)) continue;
				sig1 += (it - mean1) * (it - mean1);
				res_tmp.push_back(fabs(it - mean1));
			}
			sig1 = sqrt(sig1 / (pc_res.size() - 2));

			isFound = sig / sig1 > 2.5 || fabs(mean - mean1) > 200.0
				|| fabs(MaxValue - mean1) > (3 * (sig1 > 100.0 ? sig1 : 100.0));
			if (!isFound) continue;
			mean = mean1;
			sig = sig1;
			bad_sats.insert(useful_sats[maxPos]);
			pc_res.erase(pc_res.begin() + maxPos);
			useful_sats.erase(useful_sats.begin() + maxPos);
		}

		int nbad = 0;
		for (auto sat : _sat_list)
		{
			if (bad_sats.find(sat) == bad_sats.end()) continue;
			if (fabs(_turbo_data[sat][_crt_epo].obs[4]) <= _pc_limit) continue;
			flag_tmp = _turbo_data[sat][_crt_epo].iflag;
			_turbo_data[sat][_crt_epo].iflag = _setFlag(flag_tmp, "PCBAD");
			_log->comment(1, _crt_site, "Flagged Bad PC " + sat + "  at Epoch "
				+ int2str(_crt_epo) + "  pc_residuals and threshold: " +
				dbl2str(_turbo_data[sat][_crt_epo].obs[4]) + dbl2str(_pc_limit));
			nbad++;
		}

		if (nbad >= 3)
		{
			_log->comment(1, _crt_site, "Too many bad ranges, be sure the coordinates used are good enough!");
		}

		if (pc_res.size() != 0) _turbo_time[_crt_epo] = _turbo_time[_crt_epo] - mean / CLIGHT;

		return;
	}

	bool t_gexeturboedit::_removeShort(double length_short, string  sat)
	{
		// remove short piece
		bool is_removed = false;

		vector<int> search_flag_data;
		search_flag_data.push_back(-999);   // no use
		int last_valid_epo = 0;
		int iepo = 0;
		// mark large gap and first epoch
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			search_flag_data.push_back(_turbo_data[sat][iepo].iflag);
			if (!_isTrue(_turbo_data[sat][iepo].iflag, "OK")) continue;  // not usable data

			if (last_valid_epo == 0)
			{
				_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "GAP");
			}
			else
			{
				if (_turbo_time[iepo].diff(_turbo_time[last_valid_epo]) > _length_gap)
				{
					_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "GAP");
					_log->comment(1, _crt_site, "Flagged gap at " + int2str(iepo)
						+ ", last good epoch  " + int2str(last_valid_epo));
				}
			}
			last_valid_epo = iepo;
			search_flag_data[iepo] = _turbo_data[sat][iepo].iflag;  // update iflag
		}

		// no usable data
		if (last_valid_epo <= 0)
		{
			_log->comment(1, _crt_site, "No data to remove: " + sat);
			return is_removed;
		}

		int j = 1;
		int i, k;
		while (j <= _nepoch) {
			// find the first ambiguity
			i = _findFlag(j, _nepoch, search_flag_data, "AMB", "+");
			if (i == -999)  break;

			// find the next ambiguity or end of the data set
			j = _findFlag(i + 1, _nepoch, search_flag_data, "AMB", "+");
			if (j == -999) j = _nepoch + 1;

			// find backwards the last usable epoch
			k = _findFlag(i, j - 1, search_flag_data, "OK", "-");

			// count the number of usable
			int ngood = 1;  // for epoch i
			for (iepo = i + 1; iepo <= k; iepo++)
			{
				if (_isTrue(search_flag_data[iepo], "OK")) ngood++;
			}

			// Removed short
			if (_turbo_time[k].diff(_turbo_time[i + 1]) < length_short
				|| ngood * _intv <= length_short / 2)
			{
				_log->comment(1, _crt_site, "Removed short, from epoch "
					+ int2str(i) + " to " + int2str(k));
				for (iepo = i; iepo <= k; iepo++)
				{
					if (_isTrue(search_flag_data[iepo], "OK"))
					{
						_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "SHRT");
						search_flag_data[iepo] = _turbo_data[sat][iepo].iflag;
					}
				}
				is_removed = true;
			}

			j = k + 1;
		}
		return is_removed;
	}

	void t_gexeturboedit::_checkLWLG(string sat)
	{
		int nused = 0;
		for (auto &it_time : _turbo_data[sat])
		{
			if (!_isTrue(it_time.iflag, "OK")) continue;
			nused++;
		}
		if (nused > 0)
		{
			_editWidelane(sat);
			_checkIonosphere(sat);
		}

		while (true)
		{
			if (!_removeShort(_length_short, sat)) break;
		}
	}

	void t_gexeturboedit::_editWidelane(string sat)
	{
		vector<int> search_flg;
		search_flg.push_back(999);   // no use
		int iepo = 0;
		// simply check for jump
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			search_flg.push_back(3);
			if (!_isTrue(_turbo_data[sat][iepo].iflag, "OK")) continue; // OK = GOOD+AMB
			search_flg[iepo] = 1;
			if (!_isTrue(_turbo_data[sat][iepo].iflag, "LWJUMP")
				&& !_isTrue(_turbo_data[sat][iepo].iflag, "GAP"))       //排除上述情况，剩下的基本就是正常的MW值
			{
				search_flg[iepo] = 0;
			}
		}


		//  sequential mean of NW and flag possible are apply to detect detect cycle slips 
		//          ( by testing  dabs(nwi-meani) > limit cycles)
		// if a data point is flagged, mean calculation is re-initialized by finding the
		// next two points with a dif.less than limit.
		int kobs = 0, last_epo = 0;
		double mean_mw, mw_diff, mw_adjacent_epo;
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			if (search_flg[iepo] > 1) continue;    // data with bad point
			if (search_flg[iepo] == 1) kobs = 0;   // possible exsit LWJUMP/GAP, piece start

			if (last_epo >= 1)
			{
				mw_adjacent_epo = _turbo_data[sat][last_epo].obs[2] - _turbo_data[sat][iepo].obs[2];
			}

			if (kobs == 0)                              // first point. piece start
			{
				mean_mw = _turbo_data[sat][iepo].obs[2];
				search_flg[iepo] = 1;
				kobs = 1;
			}
			else if (kobs == 1)                        // second point
			{
				mw_diff = _turbo_data[sat][iepo].obs[2] - mean_mw;
				if (fabs(mw_diff) <= _lw_limit)        // two points are ok
				{
					kobs++;
					mean_mw = mean_mw + mw_diff / kobs;
				}
				else
				{
					_log->comment(1, _crt_site, "Widelane bad point, " + int2str(iepo)
						+ "  " + dbl2str(mw_adjacent_epo));
					search_flg[last_epo] = 2;                 // bad point = 2
					search_flg[iepo] = 1;                     // piece start = 1
					mean_mw = _turbo_data[sat][iepo].obs[2];
				}
			}
			else                                       // third or later point
			{
				mw_diff = _turbo_data[sat][iepo].obs[2] - mean_mw;
				if (fabs(mw_diff) <= _lw_limit ||
					fabs(mw_diff) <= 1.4 * _lw_limit && fabs(mw_adjacent_epo) <= 0.5)
				{
					kobs++;
					mean_mw = mean_mw + mw_diff / kobs;
					if (search_flg[last_epo] == 1)
					{
						_log->comment(1, _crt_site, "Widelane bad point, " + int2str(last_epo)
							+ "  " + dbl2str(mw_adjacent_epo));
						search_flg[last_epo] = 2;
					}
				}
				else                                  // possible cycle slip
				{
					if (search_flg[last_epo] == 1)           // set crt epo as second point
					{
						_log->comment(1, _crt_site, "Widelane possible jump, " + int2str(last_epo));
						kobs = 1;
						mean_mw = _turbo_data[sat][last_epo].obs[2];
						mw_diff = _turbo_data[sat][iepo].obs[2] - mean_mw;
						if (fabs(mw_diff) <= _lw_limit)
						{
							kobs++;
							mean_mw = mean_mw + mw_diff / kobs;
						}
						else                         // set crt epo as bad point
						{
							_log->comment(1, _crt_site, "Widelane bad point, " + int2str(iepo)
								+ "  " + dbl2str(mw_adjacent_epo));
							search_flg[last_epo] = 2;
							search_flg[iepo] = 1;
							mean_mw = _turbo_data[sat][iepo].obs[2];
						}
					}
					else
					{
						search_flg[iepo] = 1;
					}					
				}
			}
			last_epo = iepo;
		}

		// set flag
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			if (search_flg[iepo] == 1)
			{
				if (!_isTrue(_turbo_data[sat][iepo].iflag, "LWJUMP") 
					&& !_isTrue(_turbo_data[sat][iepo].iflag, "GAP"))
				{
					_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "LWJUMP");
				}
			}
			else if (search_flg[iepo] == 2)
			{
				_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "LWBAD");
			}
		}

	}

	void t_gexeturboedit::_checkIonosphere(string sat)
	{
		vector<int> search_flg;
		search_flg.push_back(999);  // no use, for counts
		int iepo = 0;
		// simply check for jump
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			search_flg.push_back(2);
			if (!_isTrue(_turbo_data[sat][iepo].iflag, "OK")) continue;
			search_flg[iepo] = 1;
			if (!_isTrue(_turbo_data[sat][iepo].iflag, "LGJUMP")) search_flg[iepo] = 0;   // Not LGJUMP
		}

		// loop epochs
		int ibeg, iend, kobs, i;        // first/last usable epoch, useful epo_num, loop useful epochs
		vector<double> inp_lg, inp_ti, inp_res;
		vector<int> inp_flg;
		for (iepo = 1; iepo <= _nepoch; iepo++)
		{
			if (search_flg[iepo] == 2) continue;     // exclude bad point

			// search backward 5 epochs flagged as ok
			if (_searchEpoch(search_flg, iepo, 0, "-", ibeg) == 0)
			{
				_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "LGJUMP");
				continue;
			}

			// search forwards, be aware that we have at least one usable point iepo.
			_searchEpoch(search_flg, iepo, _nepoch + 1, "+", iend);

			// total epochs
			kobs = iend - ibeg + 1;
			// insert relavant elements
			inp_lg.clear(); inp_ti.clear(); inp_flg.clear(); inp_res.clear();
			for (i = ibeg; i <= iend; i++)
			{
				inp_lg.push_back(_turbo_data[sat][i].obs[1]);
				inp_res.push_back(_turbo_data[sat][i].obs[5]);
				inp_flg.push_back(search_flg[i]);
				inp_ti.push_back(_turbo_time[i].diff(_beg_time));
			}

			// check for jump within the selected piece
			double rms = 0.0;
			bool MaybeNotjump = _checkForJump("LGC", inp_ti, inp_lg, inp_flg, inp_res, rms);
			// update search_flg
			for (i = ibeg; i <= iend; i++)
			{
				search_flg[i] = inp_flg[i - ibeg];
			}
			// true, valid check , may not exsit LG jump
			if (MaybeNotjump)
			{
				// update turbo data
				_turbo_data[sat][iepo].obs[5] = inp_res[iepo - ibeg];
				_turbo_data[sat][iepo].obs[6] = rms;
				// residual control only
				if (double_eq(_lg_rms_limit, 0.0) && fabs(_turbo_data[sat][iepo].obs[5]) <= _lg_limit) {
					continue;
				}
				// with rms control
				if (!double_eq(_lg_rms_limit, 0.0) && rms <= _lg_rms_limit &&
					fabs(_turbo_data[sat][iepo].obs[5]) <= (3 * rms > _lg_limit ? 3 * rms : _lg_limit)) {
					continue;
				}
			}

			_turbo_data[sat][iepo].iflag = _setFlag(_turbo_data[sat][iepo].iflag, "LGJUMP");
		}
	}

	bool t_gexeturboedit::_checkForJump(string strflag, const vector<double>& ti,
		const vector<double>& values, vector<int>& flag, vector<double>& res, double& rms)
	{
		// with coefficients of polynomial, degree = 2
		vector<double> coeff;
		coeff.push_back(0.0); coeff.push_back(0.0);
		coeff.push_back(0.0); coeff.push_back(0.0);


		vector<int> ipt;           // with information about used epoch, default is -1
		int kobs = ti.size();      // number of obs
		int epo0 = round(fmod(ti[0], 86400.0) / _intv) + 1;  // sod in a single day
		double pre_rms = 1.e10;    // previous rms
		int degree = 0, nflag = 0, iter = 0, iepo = 0;

		bool iteration = true;
		while (iteration)
		{
			if (!_polynomialFit(degree, ti, values, flag, coeff, res, ipt, rms))
			{
				_log->comment(1, _crt_site, "Ploydf error!");
				return false;
			}

			// detecting flagged number
			nflag = 0;
			for (iepo = 0; iepo < kobs; iepo++)
			{
				if (ipt[iepo] == -1) continue;

				if (fabs(res[iepo]) > (3 * rms > 0.30 ? 3 * rms : 0.30))// residuals with 3 times RMS
				{
					if (flag[iepo] == 0)
					{
						_log->comment(1, _crt_site, strflag + " flagged(b) : at Epoch " + int2str(epo0 + iepo)
							+ "   " + dbl2str(ti[iepo]) + "  [max(0.30,3rms)] -- 3rms=" + dbl2str(3 * rms)
							+ " -- residuals=" + dbl2str(res[iepo]));
						nflag++;
						flag[iepo] = 1;
					}
				}
			}
			// Number of iterations
			iter++;
			iteration = false;

			if (nflag > 0)
			{
				iteration = true;
			}
			else if (rms > 0.3)   // rms threshold (unit error)
			{
				iteration = true;
				if (rms / pre_rms > 0.95)  // have not obvious change, add degree
				{
					degree++;
					iter = 1;
				}
				if (degree > 2) iteration = false;
			}

			pre_rms = rms;
			if (iteration && iter <= 2) iteration = true;
		}

		return true;
	}

	bool t_gexeturboedit::_polynomialFit(int degree, const vector<double>& X, const vector<double>& Y,
		const vector<int>& L, vector<double>& C, vector<double>& V, vector<int>& ipt, double& rms)
	{
		ipt.clear();        // ipt  re-initialization for next time
		// normalisation of independent argument
		double Xmax = -1.e20;
		double Xmin = 1.e20;
		int N = X.size();
		int m, i, j, k;
		// searching the Max.  and  min.  Independent argument values
		for (i = 0; i < N; i++)
		{
			ipt.push_back(-1);    // flag used epoch
			// L: 0: best - NO LG/LC/.. JUMP data; 1: Followed by best - OK data[Jump + GOOD]; 2: Not OK
			// Preset Independent variable search range
			if (L[i] <= 1)        
			{
				Xmax = X[i] > Xmax ? X[i] : Xmax;
				Xmin = X[i] < Xmin ? X[i] : Xmin;
				V[i] = 0.0;
			}
		}
		// No way to search
		if (Xmax == Xmin) return false;

		double dx = (Xmax + Xmin) / 2.0;
		double ft = 2.0 / (Xmax - Xmin);

		// initial importent parameter
		Matrix Q; ColumnVector F; ColumnVector A;
		if (degree > 0)
		{
			Q.ReSize(degree, degree); Q = 0.0;
			F.ReSize(degree);         F = 0.0;
			A.ReSize(degree);         A = 0.0;
		}

		int neffective_obs = 0;   // number of obs

		// loop over all functional values	
		double Xnorm, Xnorj;
		for (j = N - 1; j >= 1; j--)   // From the last to the second
		{
			if (L[j] == 0)  // get first usable functional value, must best
			{
				// searching next usable functional value to form difference
				m = j - 1;
				while (m >= 0 && L[m] > 1)  m--;
				if (m != -1)     // get two obs
				{
					Xnorj = (X[j] - dx)*ft;
					Xnorm = (X[m] - dx)*ft;
					neffective_obs++;                           // Number of observations
					if (degree <= 0) continue;
					// computaion of a-matrix (row number j)
					for (k = 1; k <= degree; k++)
					{
						A(k) = pow(Xnorm, k) - pow(Xnorj, k);   // equal to coefficient matrix
					}
					// contribution to q - matrix
					Q += A * A.t();                             // equal to BTPB
					// contribution to right hand side
					for (i = 1; i <= degree; i++)
					{
						F(i) += A(i) * (Y[m] - Y[j]);           // equal to BTPL
					}
				}
			}
		}

		// not enough obs < number of parameters
		if (neffective_obs < degree) return false;

		// solution vector (polynomial coefficients) equal to inv(BTPB)BTPL
		// Check Matrix singularity
		if (degree > 0)
		{
			Matrix solution;
			if (double_eq(Q.maximum_absolute_value(), 0.0)) return false;
			
			try
			{
				solution << Q.i() * F;
			}
			catch (exception e)
			{
				return false;
			}

			for (i = 1; i <= degree; i++)
			{
				C[i - 1] = solution(i, 1);
			}
		}

		//  residuals, rms
		rms = 0.0;
		double Vmax = 0.0, ys = 0.0;
		for (j = N - 1; j >= 1; j--)
		{
			if (L[j] <= 1)  // same ways ..... like before
			{
				// searching next usable functional value to form difference
				m = j - 1;
				while (m >= 0 && L[m] > 1)  m--;
				if (m != -1)
				{
					Xnorj = (X[j] - dx)*ft;
					Xnorm = (X[m] - dx)*ft;

					ys = 0.0;
					if (degree > 0)
					{
						for (k = 1; k <= degree; k++)
						{
							ys += C[k - 1] * (pow(Xnorm, k) - pow(Xnorj, k));
						}
					}

					V[j] = ys - (Y[m] - Y[j]);  // get residuals

					if (L[j] == 0)    // calculate rms with best data
					{
						if (fabs(V[j]) > Vmax) Vmax = fabs(V[j]);
						rms += V[j] * V[j];
					}

					ipt[j] = m;
				}
			}
		}

		double rms1;
		if (neffective_obs - degree != 0 && rms > 0.0)   // judge Degrees of freedom to compute Unit weight error
		{
			Vmax = rms - Vmax * Vmax;
			rms = sqrt(rms / (neffective_obs - degree));   // Unit weight error
			if (neffective_obs - degree - 1 != 0 && Vmax > 0.0)
			{
				rms1 = sqrt(Vmax / (neffective_obs - degree - 1));
				if (rms / rms1 > 2.0) rms = rms1;
			}

			return true;
		}
		else
		{
			_log->comment(2, _crt_site, "BAD RMS, " + dbl2str(rms) +
				"  number of effective obs and degree  " + int2str(neffective_obs)
				+ "  " + int2str(degree));
			return false;
		}
	}

	void t_gexeturboedit::_printProcReport(string site, string& decision)
	{
		map<int, map <string, int> > sat_state;  // five state/sat/number
		map<int, int> state_sum;                 // five sate/number
		map<string, bool> lfirst_sat;            // first_sats
		int useful_sat = 0;                      // used sat number
		for (auto it_sat : _turbo_data)
		{
			string sat = it_sat.first;
			lfirst_sat[sat] = true;
			for (auto it_time : it_sat.second)
			{
				if (_isTrue(it_time.iflag, "NODATA")) continue;

				sat_state[1][sat] += 1;                            // 1: Total observatons     
				if (_isTrue(it_time.iflag, "NO4"))
				{ 
					sat_state[4][sat] += 1;                        // 4: Incomplete observations   
				}
				else if (_isTrue(it_time.iflag, "LOWELE"))
				{
					sat_state[5][sat] += 1;                        // 5: Low elevation observations             
				}
				else if (!_isTrue(it_time.iflag, "OK"))
				{
					sat_state[2][sat] += 1;                        // 2: No-brd+Bad-brd+Short+PC/LW/LG-Bad+Shadow            
				}                                        
				else if (!_isTrue(it_time.iflag, "GOOD"))
				{
					if (lfirst_sat[sat]) lfirst_sat[sat] = false;
					else                  sat_state[3][sat] += 1;  // 3: OK-GOOD[Gap+LWJump+LGJump+LLI], means new ambiguities
				}
			}

			// how many observations for TOTAL,NO4,LOWELE,OK,GOOD
			if (sat_state[1][sat] == 0) continue;
			useful_sat++;
			state_sum[1] += sat_state[1][sat];
			state_sum[2] += sat_state[2][sat];
			state_sum[3] += sat_state[3][sat];
			state_sum[4] += sat_state[4][sat];
			state_sum[5] += sat_state[5][sat];
		}

		map<int, int> nobs_epo;    // nbos each epoch
		map<int, int> nepo_nsv;    // e.g 1 obs have 3 epochs, 2 obs have 10 epochs, ...


		int kepo4 = 0;
		int kepo4_nobs = 0;
		int nepo_input = 1;
		bool linput;
		for (int i = 1; i <= _nepoch; i++)
		{
			linput = false;
			nobs_epo[i] = 0;
			for (auto sat : _sat_list)
			{
				if (!_isTrue(_turbo_data[sat][i].iflag, "NODATA"))
				{
					linput = true;
				}

				if (_isTrue(_turbo_data[sat][i].iflag, "OK"))
				{
					nobs_epo[i] += 1;
				}
			}
			if (linput) nepo_input++;
			nepo_nsv[nobs_epo[i]] += 1;
			if (nobs_epo[i] >= 4)
			{
				kepo4++;
				kepo4_nobs += nobs_epo[i];
			}
		}

		double mean_namb_per_prn = 0.0;
		if (useful_sat != 0) mean_namb_per_prn = state_sum[3] / (useful_sat*1.0);

		double mean_nprn_per_epo = 0.0;
		if (kepo4 != 0) mean_nprn_per_epo = kepo4_nobs / (kepo4 * 1.0);

		double percent_kepo4 = 0.0;
		// i.e. useful_sat != 0
		if (state_sum[1] != 0) percent_kepo4 = kepo4 / (nepo_input * 1.0);


		decision = "GOOD";
		if (_check_net)
		{
			if (percent_kepo4 < _min_percent*1.e-2)
			{
				decision = "BAD too many removed";
			}
			else if (mean_namb_per_prn > _max_mean_namb)
			{
				decision = "BAD too many AMBs";
			}
			else if (mean_nprn_per_epo < _min_mean_nprn)
			{
				decision = "BAD too small mean nprn";
			}
		}


		_log->comment(1, _crt_site, "+++  Summary  +++");
		_log->comment(1, _crt_site, " Site and Evaluation : " + site + "   " + decision);
		_log->comment(1, _crt_site, " #EPOCH > 4_SAT      : " + dbl2str(percent_kepo4*100) + "%");
		_log->comment(1, _crt_site, " MEAN_#AMB_PER_PRN   : " + dbl2str(mean_namb_per_prn));
		_log->comment(1, _crt_site, " MEAN_#PRN_PER_EPOCH : " + dbl2str(mean_nprn_per_epo));
		_log->comment(1, _crt_site, " NUMBER_OF_OBS       :    #TOTAL:   " + int2str(state_sum[1]) + 
			"   #REMOVED:   "+ int2str(state_sum[2]) + "   #LOWELEV:   " + int2str(state_sum[5]) +
			"   #AMB:   " + int2str(state_sum[3]));
		stringstream str_prn, str_total, str_removed, str_no4, str_lowelev, str_amb;
		str_prn     << " PRN      TOTAL";
		str_total   << " #TOTAL   " << setw(5) << state_sum[1];
		str_removed << " #REMOVED " << setw(5) << state_sum[2];
		str_no4     << " #NO_4TYP " << setw(5) << state_sum[4];
		str_lowelev << " #LOWELEV " << setw(5) << state_sum[5];
		str_amb     << " #AMB     " << setw(5) << state_sum[3];
		for (auto sat : _sat_list)	
		{
			if (sat_state[1][sat] == 0) continue;
			str_prn     << "  " + sat;
			str_total   << setw(5) << sat_state[1][sat];
			str_removed << setw(5) << sat_state[2][sat];
			str_no4     << setw(5) << sat_state[4][sat];
			str_lowelev << setw(5) << sat_state[5][sat];
			str_amb     << setw(5) << sat_state[3][sat];
		}
		_log->comment(1, _crt_site, str_prn.str());
		_log->comment(1, _crt_site, str_total.str());
		_log->comment(1, _crt_site, str_removed.str());
		_log->comment(1, _crt_site, str_no4.str());
		_log->comment(1, _crt_site, str_lowelev.str());
		_log->comment(1, _crt_site, str_amb.str());
		
		stringstream str_svobs, str_epoch;
		str_svobs << " #SV obs. ";
		str_epoch << " #epoch   ";
		for (int j = 0; j <= 36; j++)
		{
			str_svobs << setw(5) << j;
			str_epoch << setw(5) << nepo_nsv[j];
		}
		_log->comment(1, _crt_site, str_svobs.str());
		_log->comment(1, _crt_site, str_epoch.str());
		_log->comment(1, _crt_site, "---  Summary  ---");
	}

	bool t_gexeturboedit::_setSingleAmbflag(string site)
	{	
		map<string, map<int, int>> local_flag;
		map<string, vector<int>> search_flag_data;
		//map<int,int> namb_epo;
		int iepo, jepo/*, kepo*/;
		for (auto sat : _sat_list)
		{
			search_flag_data[sat].push_back(999);
			for (iepo = 1; iepo <= _nepoch; iepo++)
			{
				search_flag_data[sat].push_back(_turbo_data[sat][iepo].iflag);
				local_flag[sat][iepo] = 0;
				//namb_epo[iepo] = 0;
			}
		}

		// Ambiguities infomation flagged at local_flag
		// local_flag[sat][iepo]==iepo BAD data
		// local_flag[sat][iepo] < 0   AMB data
		// local_flag[sat][iepo] >iepo DEL data
		ambflag_hd ambflag_head;
		//ambflag_head.new_rm_obs = 0;
		//ambflag_head.new_amb = 0;
		//ambflag_head.avaiable_obs = 0;
		ambflag_head.software = "GREAT-PreEdit";
		ambflag_head.site_name = _crt_site;
		/*ambflag_head.prn_list = _SYS_Sats;*/
		ambflag_head.proc_band = _SYS_Bands;
		for (auto sat : _sat_list)
		{
			iepo = 0;
			while (iepo < _nepoch)
			{
				iepo++;
				// check obs or not
				if (_isTrue(_turbo_data[sat][iepo].iflag, "NODATA")) continue;
				// select bad point 
				if (!_isTrue(_turbo_data[sat][iepo].iflag, "OK"))
				{
					jepo = iepo;
					// Traverse from the current epoch to the end, if the data is OK, jump out
					while (jepo <= _nepoch && !_isTrue(_turbo_data[sat][jepo].iflag, "OK"))
					{
						// Delete an observation if it exists
						if (!_isTrue(_turbo_data[sat][jepo].iflag, "NODATA"))
						{
							/*ambflag_head.new_rm_obs += 1;*/
							local_flag[sat][iepo] = jepo;   // iepo->jepo  bad duration
						}
						jepo++;
					}
					iepo = jepo - 1;  // Minus 1 because jepo adds 1
				}
				else                  // OK data
				{
					if (!_isTrue(_turbo_data[sat][iepo].iflag, "GOOD"))  // OK-GOOD：insert AMB because of GAP/JUMP
					{
						//  find the next ambiguity or end of the data set
						jepo = _findFlag(iepo + 1, _nepoch, search_flag_data[sat], "AMB", "+");
						if (jepo == -999)  jepo = _nepoch + 1;

						// find backwards the last usable epoch
						jepo = _findFlag(iepo + 1, jepo - 1, search_flag_data[sat], "GOOD", "-");
						if (jepo == -999) jepo = iepo;

						// accumulate namb per epoch
						/*for (kepo = iepo; kepo <= jepo; kepo++)
						{
							namb_epo[kepo] += 1;
						}*/
						// new amb num
						/*ambflag_head.new_amb += 1;*/

						local_flag[sat][iepo] = -jepo;   // New amb 是负数
					}
					/*ambflag_head.avaiable_obs += 1;*/
				}
			}
		}

		// update ambflag header
		/*ambflag_head.intv = _intv;*/
		/*ambflag_head.duration = int(_end_time.diff(_beg_time));*/
		/*ambflag_head.beg_mjd = _beg_time.mjd();*/
		/*ambflag_head.beg_sod = _beg_time.sod() + _beg_time.dsec(); */	
		ambflag_head.beg_time = _beg_time;
		ambflag_head.end_time = _end_time;
		ambflag_head.interval = _intv;

		//int max_nobs = -1;
		//for (iepo = 1; iepo <= _nepoch; iepo++)
		//{
		//	max_nobs = max_nobs > namb_epo[iepo] ? max_nobs : namb_epo[iepo];
		//}
		/*ambflag_head.max_amb_1epo = max_nobs;*/

		// add ambflag_head
		_all_ambflag->addAmbFlagHead(site, ambflag_head);
		// add ambflag data
		if (!_setSingleAmbflagData(site, local_flag)) return false;

		else return true;
	}

	bool t_gexeturboedit::_setSingleAmbflagData(string site, map<string, map<int, int>>& sat_epo_beg_end)
	{
		ambflag_data AmbFlag_data;
		for (int iepo = 1; iepo <= _nepoch; iepo++)
		{
			for (std::string sat : _sat_list)
			{	
				AmbFlag_data.reason = "RN_     ";
				if (sat_epo_beg_end[sat][iepo] == iepo)  // End epoch is stored
				{
					AmbFlag_data.identify = "BAD";
					/*AmbFlag_data.iflag = "5";*/
					AmbFlag_data.reason = _strFlagDescription(sat, "BAD", iepo);
				}
				else if (sat_epo_beg_end[sat][iepo] > iepo)
				{
					AmbFlag_data.identify = "DEL";
					/*AmbFlag_data.iflag = "6";*/
					AmbFlag_data.reason = _strFlagDescription(sat, "DEL", iepo);
				}
				else if (sat_epo_beg_end[sat][iepo] < 0)
				{
					AmbFlag_data.identify = "AMB";
					/*AmbFlag_data.iflag = "1";*/
					AmbFlag_data.reason = _strFlagDescription(sat, "AMB", iepo);
					sat_epo_beg_end[sat][iepo] = -sat_epo_beg_end[sat][iepo];
				}

				if (AmbFlag_data.reason == "RN_Unkown_Amb_Type" || AmbFlag_data.reason == "RN_Unkown_Bad_Type")
				{
					_log->comment(1, _crt_site, AmbFlag_data.reason + " at Epoch  " + int2str(iepo) +
							+ "  " + sat + ", iflag= " + int2str(_turbo_data[sat][iepo].iflag));		
					return false;
				}

				if (AmbFlag_data.reason != "RN_     ")
				{
					AmbFlag_data.beg_epo = iepo;
					AmbFlag_data.end_epo = sat_epo_beg_end[sat][iepo];
					//AmbFlag_data.C1 = 0.0;
					//AmbFlag_data.C2 = 0.0;
					_all_ambflag->addAmbFlagData(site, sat, AmbFlag_data);
				}
			}
		}
		return true;
	}

	string t_gexeturboedit::_strFlagDescription(string sat, string str3, int epo)
	{
		string str_back = "     ";
		if (str3 == "BAD")
		{
			if      (_isTrue(_turbo_data[sat][epo].iflag, "LOWELE"))     str_back = "lowelevation";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "SHRT"))       str_back = "shortpiece";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "LWBAD"))      str_back = "badwidelane";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "LGBAD"))      str_back = "badionosphere";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "NO4"))        str_back = "lessthan4obs";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "PCBAD"))      str_back = "badrange";		
			else if (_isTrue(_turbo_data[sat][epo].iflag, "ASHADOW"))    str_back = "aftershadow";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "NOBRD"))      str_back = "nobrd";
			else                                                         str_back = "Unkown_Bad_Type";
		}
		else if (str3 == "AMB")
		{
			if      (_isTrue(_turbo_data[sat][epo].iflag, "GAP"))    str_back = "biggap";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "LWJUMP")) str_back = "widelanejump";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "LGJUMP")) str_back = "iono.jump";
			else if (_isTrue(_turbo_data[sat][epo].iflag, "LLI"))    str_back = "flaginrinex";
			else                                                     str_back = "Unkown_Amb_Type";
		}
		else   // DEL
		{
			str_back = "mixed";
		}
		str_back = "RN_" + str_back;
		return str_back;
	}

	bool t_gexeturboedit::_encoderProduct(string site)
	{
		if (_all_ambflag->getAllAmbFlag().find(site) == _all_ambflag->getAllAmbFlag().end())
		{
			_log->comment(1, _crt_site, "No ambflag info : " + site);
			return false;
		}

		string strambflagpath = dynamic_cast<t_gsetout*>(_set)->outputs("ambflag");
		
		if (!strambflagpath.empty())
		{
			substitute(strambflagpath, "$(rec)", site, false);
			substitute(strambflagpath, "-DOY-", _beg_time.str_doy(), false);
			substitute(strambflagpath, "-YY-", _beg_time.str_yr(), false);

			string path = strambflagpath.substr(7);
			int path_idx1 = path.find_last_of("\\");
			int path_idx2 = path.find_last_of("/");
			if (path_idx1 >= 0 || path_idx2 >= 0)
			{
				path = path.substr(0, path_idx1 > path_idx2 ? path_idx1 : path_idx2);
				if (ACCESS(path.c_str(), 0) != 0)
				{
					MKDIR(path.c_str());
				}
			}
			
		}
		else
		{
			stringstream str;
			str << "." << PATH_SEPARATOR << "log_tb";

			if (ACCESS(str.str().c_str(), 0) != 0)
			{
				MKDIR(str.str().c_str());
			}

			str.str("");

			str << GFILE_PREFIX << "log_tb" << PATH_SEPARATOR << site;
			str << setw(3) << setfill('0') << _beg_time.doy() << "0."
				<< setw(2) << setfill('0') << _beg_time.yr() << "o.ambflag";
			strambflagpath = str.str();
		}

		t_gio* gout = new t_gfile;
		//set I/O
		gout->path(strambflagpath); gout->glog(_log);
		//set coder
		t_gcoder* gcoder = new t_ambflag(nullptr, "", 4096);
		gcoder->clear(); gcoder->glog(_log); gcoder->path(strambflagpath);
		gcoder->add_data("IDX", _all_ambflag);
		gout->coder(gcoder);
		// write
		gout->run_write();
		delete gout; gout = nullptr;
		delete gcoder; gcoder = nullptr;
		return true;
	}

	int t_gexeturboedit::_str2DataFlag(string data_flag)
	{
		string tmp = data_flag;
		transform(tmp.begin(), tmp.end(), tmp.begin(), ::toupper);
		if      (tmp == "GOOD")    return DATAFLAG::GOOD;
		else if (tmp == "LGJUMP")  return DATAFLAG::LGJUMP;
		else if (tmp == "LWJUMP")  return DATAFLAG::LWJUMP;
		else if (tmp == "GAP")     return DATAFLAG::GAP;
		else if (tmp == "LLI")     return DATAFLAG::LLI;
		else if (tmp == "PCBAD")   return DATAFLAG::PCBAD;
		else if (tmp == "NOBRD")   return DATAFLAG::NOBRD;
		else if (tmp == "LGBAD")   return DATAFLAG::LGBAD;
		else if (tmp == "LWBAD")   return DATAFLAG::LWBAD;
		else if (tmp == "ASHADOW") return DATAFLAG::ASHADOW;
		else if (tmp == "SHRT")    return DATAFLAG::SHRT;
		else if (tmp == "LOWELE")  return DATAFLAG::LOWELE;
		else if (tmp == "NO4")     return DATAFLAG::NO4;
		else if (tmp == "NODATA")  return DATAFLAG::NODATA;
		else                       return -1;
	}

	int t_gexeturboedit::_setFlag(int iflag, string type)
	{
		string trim_type = trim(type);
		transform(trim_type.begin(), trim_type.end(), trim_type.begin(), ::toupper);

		int set_flag = iflag;

		if (trim_type == "OK")
		{
			for (int i = 16; i <= 31; i++)
			{
				set_flag = set_flag & ~(1 << (i + 1 - 1));  // 把右数第i + 1位变成0
			}
		}
		else if (trim_type == "GOOD")
		{
			for (int i = 0; i <= 31; i++)
			{
				set_flag = set_flag & ~(1 << (i + 1 - 1));  // 把右数第i + 1位变成0
			}
		}
		else
		{
			set_flag = set_flag | (1 << (_str2DataFlag(trim_type) + 1 - 1)); // 把右数第str2DataFlag(trim_type) + 1位变成1
		}
		return set_flag;
	}

	int t_gexeturboedit::_findFlag(int istart, int istop, const vector<int>& flg, string flag_type, string direction)
	{
		int  i1, i2, istep;

		if (direction == "+") {
			i1 = istart;
			i2 = istop;
			istep = 1;
		}
		else {
			i1 = istop;
			i2 = istart;
			istep = -1;
		}

		int iepo = -999;   // if can't find, return the -1
		for (int i = i1; i != i2 + istep; i += istep) {
			if (!_isTrue(flg[i], flag_type)) {
				continue;
			}
			iepo = i;
			break;
		}

		return iepo;
	}

	bool t_gexeturboedit::_isTrue(int iflag, string type)
	{
		bool istrue = false;
		string trim_type = trim(type);
		transform(trim_type.begin(), trim_type.end(), trim_type.begin(), ::toupper);

		if (trim_type == "OK")
		{
			// note: z'FFFF0000' = -65536
			istrue = (iflag & -65536) == 0 ? true : false;
		}
		else if (trim_type == "GOOD")
		{
			istrue = iflag == 0 ? true : false;
		}
		else if (trim_type == "AMB")
		{
			if ((iflag & -65536) == 0 && iflag != 0)
			{
				istrue = true;
			}
		}
		else
		{
			int tmp = iflag | (1 << (_str2DataFlag(trim_type) + 1 - 1));
			istrue = tmp == iflag ? true : false;
		}

		return istrue;
	}

	int t_gexeturboedit::_searchEpoch(const vector<int>& flg, int crt_epo, int limit_epo, string mode, int& use_epo)
	{
		int jepo, prefix;
		int max_epo_num;
		if (mode == "-")  // backward "-"
		{
			jepo = crt_epo - 1;
			max_epo_num = 30;
			prefix = -1;
		}
		if (mode == "+")  // forward "-"
		{
			jepo = crt_epo;
			max_epo_num = 29;
			prefix = 1;
		}

		int npoint = 0;
		use_epo = crt_epo;
		while (true)
		{
			if (npoint >= 5) break;
			if (abs(crt_epo - jepo) > max_epo_num) break;
			if (jepo == limit_epo) break;
			if (flg[jepo] < 2) {
				npoint++;
				use_epo = jepo;
			}
			jepo = jepo + prefix;
		}

		return npoint;
	}

	void t_gexeturboedit::_newAmbflag()
	{
		//for (auto sat : _sat_list)
		//{
		//	if (sat.substr(0, 1) == "G") {
		//		_SYS_Sats[GPS].insert(sat);
		//	}
		//	else if (sat.substr(0, 1) == "E") {
		//		_SYS_Sats[GAL].insert(sat);
		//	}
		//	else if (sat.substr(0, 1) == "C") {
		//		_SYS_Sats[BDS].insert(sat);
		//	}
		//	else if (sat.substr(0, 1) == "R") {
		//		_SYS_Sats[GLO].insert(sat);
		//	}
		//	else if (sat.substr(0, 1) == "J") {
		//		_SYS_Sats[QZS].insert(sat);
		//	}
		//}

		for (auto system : _proc_band)
		{
			for (auto band : system.second)
			{
				switch (band)
				{
					case BAND_1: 
						if (system.first == GPS)        _SYS_Bands[GPS].insert("L1");
						else if (system.first == QZS)   _SYS_Bands[QZS].insert("L1");
						else if (system.first == GAL)   _SYS_Bands[GAL].insert("E1");
						else if (system.first == GLO)   _SYS_Bands[GLO].insert("G1");
						break;
					case BAND_2:
						if (system.first == BDS)        _SYS_Bands[BDS].insert("B1");
						else if (system.first == GPS)   _SYS_Bands[GPS].insert("L2");
						else if (system.first == QZS)   _SYS_Bands[QZS].insert("L2");
						else if (system.first == GLO)   _SYS_Bands[GLO].insert("G2");
						break;
					case BAND_5:
						if (system.first == GAL)        _SYS_Bands[GAL].insert("E5a");
						else if (system.first == GPS)   _SYS_Bands[GPS].insert("L5");
						else if (system.first == QZS)   _SYS_Bands[QZS].insert("L5");
						break;
					case BAND_6: 
						if (system.first == BDS)        _SYS_Bands[BDS].insert("B3");
						break;
					case BAND_7:
						if (system.first == BDS)        _SYS_Bands[BDS].insert("B2");
						else if (system.first == GAL)   _SYS_Bands[GAL].insert("E5b");
						break;				
					default: 
						break;
				}
			}
		}


	}

}


