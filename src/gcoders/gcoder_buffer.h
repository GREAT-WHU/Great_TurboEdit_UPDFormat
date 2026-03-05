#ifndef GCODER_BUFFER_H
#define GCODER_BUFFER_H

#include <string>
#include <deque>
#include <queue>

using namespace std;




namespace gnut {
	class gcoder_buffer 
	{
	public:
		gcoder_buffer();
		~gcoder_buffer();

		int size();
		int add(char* buff, int size);
		int getline(string& str, int from_pos);
		int consume(int bytes_to_eat);
		void toString(string& str);

	private:

		deque<char> _buffer;
	};

	class gcoder_char_buffer
	{
	public:
		gcoder_char_buffer();
		~gcoder_char_buffer();


		int size();
		int add(char* buff, int size);
		int getline(string& str, int from_pos);
		int consume(int bytes_to_eat);
		void toString(string& str);

	private:

		int _begpos;
		int _endpos;
		int _buffsz;
		char* _buffer;
	};
}

#endif