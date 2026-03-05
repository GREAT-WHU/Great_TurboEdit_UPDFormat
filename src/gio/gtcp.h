
#ifndef GTCP_H
#define GTCP_H

/* ----------------------------------------------------------------------

* @file gtcp.h
* @brief connect the TCP Server, receive the BNC Data from port
* @verbatim
	History
	-1.0	ShenZhiheng	      2019-10-20 creat the file.
	-1.1	ShenZhiheng	      2019-11-28 add the function for getting the lcoal host.
  @endverbatim

* @author ShenZhiheng
* @version 1.0
* @date 2019-10-20
* @license 
-----------------------------------------------------------------------*/

#ifdef _WIN32
#pragma comment(lib,"WS2_32")
#endif // _WIN32

#include <stdio.h>
#include <fstream>
#include <string>
#include <sys/types.h>

#ifdef _WIN32
#include <Windows.h>
#include <winsock.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <stdlib.h>
#include <netdb.h>
#include <arpa/inet.h>
#endif // _WIN32


#include "gio/glog.h"
#include "gutils/gmutex.h"
#include "gcoders/gcoder.h"

#define BUF_SIZE 1024

using namespace std;

namespace gnut
{
	class t_gtcp :public t_gio
	{
	public:
		t_gtcp();
		t_gtcp(const string& address);
		~t_gtcp();

		virtual  bool Client_Init();

		virtual void run_read();

	protected:
		virtual int _gio_write(const char* buff, int size);
		virtual int _gio_read(char* buff, int size);

		virtual int _localhost(string& host);

		virtual int _init_common();
		virtual int _stop_common();


		string user();
		string pwd();
		string host();
		string port();

		virtual bool glog_set(t_glog* log);


	protected:
		virtual  bool _Client_Init();


		virtual  bool _Client_Stop();



	protected:
		string _user;
		string _pwd;
		string _host;
		string _port;
		
	};

} // namespace

#endif
