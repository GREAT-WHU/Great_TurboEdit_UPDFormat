/**
*
* @verbatim
	History
	 -1.0 Guolong Feng  2020-03-20 created
  @endverbatim
* Copyright (c) 2020, Wuhan University. All rights reserved.
*
* @file		    gexeturboedit.h
* @brief		main control class for turboedit
* @author       Guolong Feng, Wuhan University
* @date		    2020-03-20
*
*/


#ifndef GEXETURBOEDIT_H
#define GEXETURBOEDIT_H

#include "gutils/ExportBase.h"
#include "gutils/gfileconv.h"

#include "gset/gsetgen.h"
#include "gset/gsetgnss.h"
#include "gset/gsetrec.h"
#include "gset/gsetbase.h"
#include "gset/gsetinp.h"
#include "gset/gsetturboedit.h"

#include "gio/glog.h"
#include "gio/gfile.h"

#include "gall/gallambflag.h"
#include "gall/gallobs.h"
#include "gall/gallnav.h"

#include "gproc/gsppflt.h"

#include "gcoders/ambflag.h"
#include <algorithm>
#include <stdint.h>
#include <string>
#if  defined _WIN32 || defined _WIN64
#include <io.h>
#include <direct.h> 
#define ACCESS(fileName,accessMode) _access(fileName,accessMode)
#define MKDIR(path) _mkdir(path)
#else
#include <unistd.h>
#include <sys/stat.h>
#define ACCESS(fileName,accessMode) access(fileName,accessMode)
#define MKDIR(path) mkdir(path,S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH)
#endif

using namespace gnut;

namespace great
{

	/** @brief ambiguity residual. */
	class t_gturbo_data
	{
	public:
		/** @brief default constructor. */
		t_gturbo_data(double flag);
		/** @brief default destructor. */
		virtual ~t_gturbo_data() {};

		int     iflag;
		double  elev;
		map<int, double> obs;

	};

	/**
	* @brief main control class for caculate clk
	*/
	class t_gexeturboedit
	{
	public:
        // ---------------------
		enum DATAFLAG {

			GOOD    = 0,
			LGJUMP  = 2,   // ambiguity inserted due to jump in ionosphere-lane
			LWJUMP  = 3,   // ambiguity inserted due to jump in wide-lane		
			GAP     = 5,   // ambiguity inserted after long gap
			LLI     = 8,   // ambiguity inserted accoording to LLI in rinex-file
            	    
			PCBAD   = 16,  // not used because of range is bad
				    
            NOBRD   = 22,  // not used because not broadcast ephemeris is available
			LGBAD   = 24,  // not used because ionosphere - lane is bad
			LWBAD   = 25,  // not used because wide - lane is bad

			ASHADOW = 27,  // not used because II / IIA after shadow
			SHRT    = 28,  // not used because data piece is too short
			LOWELE  = 29,  // not used because of lower elevation
			NO4     = 30,  // not used because the data set is not complete
			NODATA  = 31,  // No data in rinex-file
		};
		
	public:
		
		t_gexeturboedit(t_gsetbase* set, t_glog* log, t_gallobs* gobs, t_gallnav* gnav);
		virtual ~t_gexeturboedit();

		bool ProcessBatch(string site);

		void setOBJ(t_gallobj*   gobj) { _allobj = gobj; };

	protected:		
		t_gsetbase*                    _set;              ///< set
		t_glog*                        _log;              ///< log file
		///< Global Settings	       
		int                            _intv;	
		int                            _nepoch;
		t_gtime		                   _beg_time;
		t_gtime		                   _end_time;		
		set<string>                    _sys_list;
		set<string>                    _sat_list;
		set<string>                    _site_list;
		map<string, t_gtriple>         _site_crds;              ///< site coordinates
		map<GSYS, vector<GOBSBAND>>    _proc_band;              ///< process_band
		map<string, int>               _glonass_freq_id;        ///< glonass frequency id
		t_gallambflag*                 _all_ambflag;            ///< save_ambflag
		vector<t_gsppflt*>             _sppflt;		            ///< spplsq, provide init crd
		t_gallobj*                     _allobj;                 ///< For sppflt

		///< input data
		t_gallobs*       _allobs;
		t_gallnav*       _allnav;

		///< currenct processing site
		t_gtime		                         _crt_time;
		int                                  _crt_epo;
		string                               _crt_site;        ///< For Log file
		map <GSYS, vector<GOBS>>             _phase_obstype;   ///< current site/sat/epoch used obstype
		map <GSYS, vector<GOBS>>             _range_obstype;   ///< current site/sat/epoch used obstype
		map <string, vector<t_gturbo_data>>  _turbo_data;
		vector<t_gtime>                      _turbo_time;
		map <string, int>                    _last_epo;
		
		
		///< turboedit settings
		bool   _ephemeris;        ///< whether use ephemeris, default true
		bool   _site_kinematic;   ///< kinematic station is True, default False
		bool   _check_pc;         ///< check pc, default 
		bool   _check_lwlg;       ///< check LW and LG (TURBOEDIT), default True

        double _pc_limit;         ///< default 250m		
		double _lw_limit;         ///< widelane limit, default 4 cycles
		double _lg_limit;         ///< geometry_free_limit, default 1 cycles
		double _lg_rms_limit;     ///< default 2 cycles

		double _min_elev;         ///< cutoff elevation, default is 0
		int    _length_gap;       ///< length in seconds, ambiguity is inserted if data missing longer, default 600s
		int    _length_short;     ///< length in seconds, data piece shorter considered as short piece, default 1800s
		bool   _check_net;        ///< For Network Processing, PPP should Close; Whether consider following threshold, default not=false
		double _min_percent;      ///< The percentage of epochs(>4 sats) in all useful epochs
		int    _min_mean_nprn;    ///< Minimum mean sat numbers (sum of obs_number(>4 sats) / epoch_number(> 4 sats) )
		int    _max_mean_namb;    ///< Ambiguities Number / sat_number 


		///< Functions
		/**
		* @brief  output control informations
		*/
		void _outputControlInfo();

		/**
		* @brief  initial _turbo_data/_turbo_time/_last_epo for each station
		*/
		void _initTurboInfo();

		/**
	    * @brief  Run SPPflt for kinematic stations
		* @return   success or not
	    */
		bool _kinematicSPP(string site);
	
		/**
		* @brief  basic check is performed. Receiver clock bias is computed
        *         and corrected to DB%ti() if BRD is used.
		* @param[in] site       site name
		*/
		void _turboBasicCheck(string site);

		/**
		* @brief  check observations vaid or not
		* @param[in] obsdata   single observation
		* @return              valid true; not false
		*/
		bool _checkObsValid(t_gobsgnss& obsdata);

		/**
		* @brief  Combination of observations
		* @param[in] obsdata   single observation
		* @return              Ok is true; not is false
		*/
		bool _combineObservation(t_gobsgnss& obsdata);

		/**
		* @brief  compute distance between satellite and station, satellite
		*         elevation, satellite clock bias,  using the specified brd
        *         record, or the nearest record.
		* @param[in] site       site name
		* @param[in] sat        sat name
		* @param[in] distance   distance between satellite and station, meters 
		* @param[in] elev       elevation, degree
		* @param[in] sat_clk    satellite clock bias, meters
		* @return               Ok is true; not is false
		*/
		bool _getElevation(string site, string sat, double& distance, double& elev, double& sat_clk);
		//bool _getElevation(string site, t_gsatdata& satdata, double& distance, double& elev, double& sat_clk);
		
		/**
		* @brief  Combination of observations
		* @param[in] sat   sat name
		*/
		void _checkLargeCycleSlips(string sat);

		/**
		* @brief  Check range residuals at the epoch for outliers
		*/
		void _checkRange();
		
		/**
		* @brief  remove data piece with data no longer than len_short and 
        *         insert ambiguities if data gap longer than len_gap
		* @param[in] length_short  length of short piece, seconds
		* @param[in] sat           sat need to be remove short
		* @return                  false: removeShort work have been done; true: need further removement        
		*/
		bool _removeShort(double length_short, string sat);

		/**
		* @brief  single-station GPS data editing based on the turboedit
		*         algorithm by J. Blewitt. 
		* @param[in] sat       sat name
		*/
		void _checkLWLG(string sat);
	
		/**
		* @brief   edit M-W combined observations (Nw )
		* @param[in] sat       sat name
		*/		
		void _editWidelane(string sat);

		/**
		* @brief  check jumps in ionospheric observaitons
		* @param[in] sat       sat name
		*/
		void _checkIonosphere(string sat);

		/**
		* @brief  check for jump using polynomial-fitting
		* @param[in]     strflag        name of time series
		* @param[in]     ti             time series (seconds)
		* @param[in]     values         values corresponding to time series
		* @param[in&out] flag           data flag
		* @param[out]    res            vector with residuals (diff values)
		* @param[out]    rms            unit middle error of residuals
		*/
		bool _checkForJump(string strflag, const vector<double>& ti, const vector<double>& values,
			vector<int>& flag, vector<double>& res, double& rms);

		/**
		* @brief  approximation of a set of discrete functional values
		*         by a polynomial and determining the integral of the
		*         polynomial using differences of consecutive values
		* @param[in]     degree        degree of polynomial
		* @param[in]     X             vector with independent arguments
		* @param[in]     Y             vector with functional values
		* @param[in]     L             l(i)=0: value # i is used for approx.
		*                                  =1: value # i is not used for approx.
		*                          =2,3,4,...: value # i is not used at all                        
		* @param[in&out] C             vector with coefficients of polynomial
		* @param[out]    V             vector with residuals (diff approx-y)
		* @param[out]    ipt           used data flagged as its position
		* @param[out]    rms           unit middle error of residuals
		*/
		bool _polynomialFit(int degree, const vector<double>& X, const vector<double>& Y, const vector<int>& L, 
			vector<double>& C, vector<double>& V, vector<int>& ipt, double& rms);

		/**
		* @brief   write the report in log files
		* @param[in]  site       site name
		* @param[out] decision   decide whether remove short again
		*/	
		void _printProcReport(string site, string& decision);

		/**
		* @brief   add ambflag information to _all_ambflag (ambflag decoder)
		* @param[in]  site       site name
		* @return     success or not
		*/
		bool _setSingleAmbflag(string site);

		/**
		* @brief  set ambflag data to _all_ambflag
		* @param[in]  site                  site name
		* @param[in]  sat_epo_beg_end       ambflag infomation[sat/valid beg epo/valid end epo]
		* @return     success or not
		*/
		bool _setSingleAmbflagData(string site, map<string, map<int, int>>& sat_epo_beg_end);

		/**
		* @brief  get flag description(written in ambflag files)
		* @param[in]  sat         sat name
		* @param[in]  str3        AMB/DEL/BAD
		* @param[in]  epo         current epoch
		* @return                 descriptions
		*/
		string _strFlagDescription(string sat, string str3, int epo);

		/**
		* @brief  Encoder ambflag files
		* @param[in]  site        site name
		* @return                 success or not
		*/
		bool _encoderProduct(string site);

		///< Tool Functions
		/**
		* @brief  set data flag to the kind what the string described.
		* @param[in] iflag  original iflag
		* @param[in] type   string description
		* @return           new iflag
		*/
		int  _setFlag(int iflag, string type);

		/**
		* @brief  find the next epoch with the flag means `flag_type`
		* @param[in] istart     start epoch
		* @param[in] istop      end epoch. Search is done from istart to istop
		* @param[in] flg        flags
		* @param[in] flag_type  string flag
		* @param[in] direction  "+" means forward, while "-" means backward
		* @return               return found epoch, if can't find, return -999
		*/
		int _findFlag(int istart, int istop, const vector<int>& flg, string flag_type, string direction);

		/**
		* @brief  check the data flag and string-decribtion are consistant. If yes, return true.
		* @param[in] iflag  input iflag
		* @param[in] type   string description
		* @return           true are consistent, otherwise is not
		*/
		bool _isTrue(int iflag, string type);

		/**
		* @brief  search no more than 5 points are needs forwards and backwards to check LG Jump
		* @param[in] flg        searched flags
		* @param[in] crt_epo    current epoch
		* @param[in] limit_epo  set Search range (if "-",use_epo > limit_epo ; if "+", use_epo < limit_epo)
		* @param[in] mode       "+"  means forward, while "-" means backward
		* @param[in] use_epo    result
		* @return               number of eligible epochs
		*/
		int _searchEpoch(const vector<int>& flg, int crt_epo, int limit_epo, string mode, int& use_epo);

		/**
		* @brief     transform
		* @param[in] data_flag       string format of data_flag
		* @return                    DATAFLAG type of data_flag
		*/
		int _str2DataFlag(string data_flag);

		// For new ambflag
		//map<GSYS, set<string>> _SYS_Sats;
		map<GSYS, set<string>> _SYS_Bands;
		void _newAmbflag();
	};
	
}

#endif /*GTURBOEDIT_H*/