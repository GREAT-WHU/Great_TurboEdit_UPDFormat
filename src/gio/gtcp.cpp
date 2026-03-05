
/* ----------------------------------------------------------------------

-*/

/* paths:
 *            tcp://host:port
-*/

#include <cstring>
#include <iostream>

#include "gtcp.h"

using namespace std;

namespace gnut {

	t_gtcp::t_gtcp() :t_gio()
	{
		_user = "";
		_pwd = "";
		_host = "";
		_port = "";
		_log = nullptr;
	}

	t_gtcp::t_gtcp(const string & address) :t_gio()
	{
		string addr = address;
		for (int i = 0; i < address.size(); i++)
		{
			if (address[i] == ':' || address[i] == '/')addr[i] = ' ';
		}
		stringstream ss(addr);
		string type;
		_user = ""; _pwd = "";
		ss >> type >> _host >> _port;
		if (_host == "localhost"&&_localhost(_host) < 0)
		{
			if (_log) _log->comment(0, "gtcp", " error lcoal host !");
		}
	}

	t_gtcp::~t_gtcp()
	{

	}

	bool t_gtcp::Client_Init()
	{
		return _Client_Init();
	}

	void t_gtcp::run_read()
	{
		gtrace("t_gtcp::run_read");

#ifdef BMUTEX
		boost::mutex::scoped_lock lock(_mutex);
#endif
		_gmutex.lock();

		// be sure always clean decoder
		if (_coder) { _coder->clear(); }
		// For error message
		vector<string> errmsg;

		char* loc_buff = new char[_size];

		if (init_read() < 0) {
			if (_log) _log->comment(0, "gtcp", " error - connect failed");
			t_gtime::gmsleep(3000); // [ms]       // [s] linux only
		}
		int nbytes = 0;
		int decoded = 0;
		_stop = 0;
		_running = 1;

		while (1)
		{
			if (init_read() < 0) {
				if (_log) _log->comment(0, "gtcp", " error - connect failed");
				t_gtime::gmsleep(100); // [ms]       // [s] linux only
				continue;
			}
			while (((nbytes = _gio_read(loc_buff, _size)) > 0) && _stop != 1)
			{
				//    for(int i = 0; i<nbytes ; i++){ cout << loc_buff[i]; }

				// archive the stream
				_locf_write(loc_buff, nbytes);

				if (_coder && nbytes > 0) {
					decoded = _coder->decode_data(loc_buff, nbytes, _count, errmsg);
				}
				else {
					if (_log) _log->comment(2, "gio", "0 data decoded");
					decoded = 0;
				}

				//if (_log && _log->verb() >= 9) _log->comment(9, "gio", "read: " + int2str(nbytes)
				//	+ " decoded: " + int2str(decoded));
			}
		}
		_stop_common();
		delete[] loc_buff;


		_gmutex.unlock();
	}

	int t_gtcp::_gio_write(const char * buff, int size)
	{
		return 0;
	}

	int t_gtcp::_gio_read(char * buff, int size)
	{
		gtrace("t_gtcp::_gio_read");

#ifdef BMUTEX
		boost::mutex::scoped_lock lock(_mutex);
#endif
		_gmutex.lock();

		//int size = 1024;
		char *Buff = new char[size];
		int  nBytes;
		//  usleep(100);

		//  if( ( nBytes = recv(fd, Buff, sizeof(Buff)-1, type)) >= 1 ){
#ifdef _WIN32
		if ((nBytes = recv(_fd, buff, sizeof(Buff) - 1, 0)) >= 1) {

#else
		if ((nBytes = recv(_fd, Buff, sizeof(Buff) - 1, MSG_WAITALL)) >= 1) {

#endif // _WIN32

			buff[nBytes] = '\0';
			//buff = Buff;
		}
		else {
			if (_log) _log->comment(0, "gtcp", " Error any response [reading data]");
		}
		delete[] Buff;
		_gmutex.unlock();
		return nBytes;
	}

	int t_gtcp::_localhost(string & host)
	{
		try
		{
#ifdef _WIN32
			WORD wVersionRequested;
			WSADATA wsaData;
			int err;
			wVersionRequested = MAKEWORD(1, 1);
			err = WSAStartup(wVersionRequested, &wsaData);
			if (err != 0)
			{
				if (_log) _log->comment(0, "t_gtcp", "WSAStartup error ");
			}
			PHOSTENT hostinfo;
			char hostname[255] = { 0 };
			gethostname(hostname, sizeof(hostname));
			if ((hostinfo = gethostbyname(hostname)) == NULL)
			{
				errno = GetLastError();
				fprintf(stderr, "gethostbyname Error:%d\n", errno);
				return -1;
			}
			host = inet_ntoa(*(struct in_addr *) *hostinfo->h_addr_list);
			return 1;
#endif // _WIN32
		}
		catch (...)
		{
			if (_log) _log->comment(0, "t_gtcp", "get local host fail! ");
			return -1;
		}
	}

	int t_gtcp::_init_common()
	{
		struct hostent    *Host;
		struct sockaddr_in addr;

#ifdef _WIN32
		WORD wVersionRequested;
		WSADATA wsaData;
		int err;
		wVersionRequested = MAKEWORD(1, 1);
		err = WSAStartup(wVersionRequested, &wsaData);
		if (err != 0)
		{
			if (_log) _log->comment(0, "t_gtcp", "WSAStartup error ");
		}
#endif // _WIN32

		_fd = -1;
		_fd = socket(AF_INET, SOCK_STREAM, 0);
		if (socket(AF_INET, SOCK_STREAM, 0) == -1)
		{
			if (_log)_log->comment(0, strerror(errno));
		}
		if (_fd < 0) {
			if (_log)_log->comment(0, "*** Error: opening socket ***");
		}

		// HOSTNAME
		if (!(Host = gethostbyname(_host.c_str())))
		{
			if (_log)_log->comment(0, "*** Error: no such host :", _host + "***");
		}
#ifdef _WIN32
		memset((char *)&addr, 0, sizeof(addr));
#else
		bzero((char *)&addr, sizeof(addr));
#endif // _WIN32

		addr.sin_family = AF_INET;

#ifdef _WIN32
		memcpy((char*)&addr.sin_addr.s_addr, (char*)Host->h_addr, Host->h_length);
#else
		bcopy((char*)Host->h_addr, (char*)&addr.sin_addr.s_addr, Host->h_length);
#endif // _WIN32

		addr.sin_port = htons(atoi(_port.c_str()));


		// CONNECT
		try {
			if (connect(_fd, (struct sockaddr*) &addr, sizeof(addr)) < 0)
			{
				//if (_log)_log->comment(0, "***Error: connecting to:", inet_ntoa(addr.sin_addr) + '***');
			}
		}
		catch (...)
		{
			if (_log)_log->comment(0, "***Error: connecting to:", inet_ntoa(addr.sin_addr) + '***');
			return false;
		}
		return true;
	}

	int t_gtcp::_stop_common()
	{
		return 0;
	}

	string t_gtcp::user()
	{
		return _user;
	}

	string t_gtcp::pwd()
	{
		return _pwd;
	}

	string t_gtcp::host()
	{
		return _host;
	}

	string t_gtcp::port()
	{
		return _port;
	}

	bool t_gtcp::glog_set(t_glog * log)
	{
		_log = log;
		return true;
	}

	bool t_gtcp::_Client_Init()
	{
		struct hostent    *Host;
		struct sockaddr_in addr;

#ifdef _WIN32
		WORD wVersionRequested;
		WSADATA wsaData;
		int err;
		wVersionRequested = MAKEWORD(1, 1);
		err = WSAStartup(wVersionRequested, &wsaData);
		if (err != 0)
		{
			if (_log) _log->comment(0, "t_gtcp", "WSAStartup error ");
			return false;
		}
#endif // _WIN32

		_fd = -1;
		_fd = socket(AF_INET, SOCK_STREAM, 0);
		if (socket(AF_INET, SOCK_STREAM, 0) == -1)
		{
			if (_log)_log->comment(0, strerror(errno));
		}
		if (_fd < 0) {
			if (_log)_log->comment(0, "*** Error: opening socket ***");
			return false;
		}

		// HOSTNAME
		if (!(Host = gethostbyname(_host.c_str())))
		{
			if (_log)_log->comment(0, "*** Error: no such host :", _host + "***");
			return false;
		}
#ifdef _WIN32
		memset((char *)&addr, 0, sizeof(addr));
#else
		bzero((char *)&addr, sizeof(addr));
#endif // _WIN32

		addr.sin_family = AF_INET;

#ifdef _WIN32
		memcpy((char*)&addr.sin_addr.s_addr, (char*)Host->h_addr, Host->h_length);
#else
		bcopy((char*)Host->h_addr, (char*)&addr.sin_addr.s_addr, Host->h_length);
#endif // _WIN32

		addr.sin_port = htons(atoi(_port.c_str()));


		// CONNECT
		if (connect(_fd, (struct sockaddr*) &addr, sizeof(addr)) < 0)
		{
			if (_log)_log->comment(0, "***Error: connecting to:", inet_ntoa(addr.sin_addr) + '***');
			return false;
		}

		return true;
	}

	bool t_gtcp::_Client_Stop()
	{
#ifdef _WIN32
		return closesocket(_fd);
#else
		return close(_fd);
#endif // _WIN32
	}

} // namespace