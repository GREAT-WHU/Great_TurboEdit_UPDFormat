#ifndef BASE_EXPORT_H
#define BASE_EXPORT_H


// 禁用VS警告
#if defined(_MSC_VER)
#pragma warning( disable : 4244 )
#pragma warning( disable : 4251 )
#pragma warning( disable : 4275 )
#pragma warning( disable : 4512 )
#pragma warning( disable : 4267 )
#pragma warning( disable : 4702 )
#pragma warning( disable : 4511 )
#pragma warning( disable : 4996 )
#endif

#ifdef _MSC_VER
# if (_MSC_VER >= 1300)
#  define __STL_MEMBER_TEMPLATES
# endif
#endif

//#include <vld.h>

#include <string>
#include <vector>
#include <algorithm>
#include <map>
#include <set>
#include <string.h>
#include <stdio.h>
#include <iostream>

using namespace std;

#endif //BASE_EXPORT_H

