#Minimum requirement of CMake version : 3.0.0
cmake_minimum_required(VERSION 3.0.0)

#Project name and version number
project(GREAT-PreEdit VERSION 0.1.0)

set(ROOT ${PROJECT_SOURCE_DIR})
# set include path
include_directories(${ROOT}/src)

SET_PROPERTY(GLOBAL PROPERTY USE_FOLDERS ON)

# for all the header files and source_files
file(GLOB_RECURSE header_files ${ROOT}/src/*.h ${ROOT}/src/*.hpp)
file(GLOB_RECURSE source_files ${ROOT}/src/*.cpp)


if(CMAKE_SYSTEM_NAME MATCHES "Windows")
	# find files and put them into different groups
	file(GLOB gall_header_files 	src/gall/*.h)
	file(GLOB gcoders_header_files 	src/gcoders/*.h)
	file(GLOB gdata_header_files 	src/gdata/*.h)
	file(GLOB gio_header_files 		src/gio/*.h)
	file(GLOB gmodels_header_files 	src/gmodels/*.h)
	file(GLOB gproc_header_files 	src/gproc/*.h)
	file(GLOB gprod_header_files 	src/gprod/*.h)
	file(GLOB gset_header_files 	src/gset/*.h)
	file(GLOB gutils_header_files 	src/gutils/*.h)
	file(GLOB pugixml_header_files 	src/pugixml/*.hpp)
	file(GLOB newmat_header_files	src/newmat/*.h)

	file(GLOB gall_source_files 	src/gall/*.cpp)
	file(GLOB gcoders_source_files 	src/gcoders/*.cpp)
	file(GLOB gdata_source_files 	src/gdata/*.cpp)
	file(GLOB gio_source_files 		src/gio/*.cpp)
	file(GLOB gmodels_source_files 	src/gmodels/*.cpp)
	file(GLOB gproc_source_files 	src/gproc/*.cpp)
	file(GLOB gprod_source_files 	src/gprod/*.cpp)
	file(GLOB gset_source_files 	src/gset/*.cpp)
	file(GLOB gutils_source_files 	src/gutils/*.cpp)
	file(GLOB pugixml_source_files 	src/pugixml/*.cpp)
	file(GLOB newmat_source_files	src/newmat/*.cpp)

	# add files to project
	source_group("CMake Files"  FILES CMakeLists.txt)
	source_group("Header Files" FILES header_files)
	source_group("Soruce Files" FILES source_files)
	
	source_group("Header Files\\gall"	    FILES ${gall_header_files})
	source_group("Header Files\\gcoders"	FILES ${gcoders_header_files})
	source_group("Header Files\\gdata"		FILES ${gdata_header_files})
	source_group("Header Files\\gio"		FILES ${gio_header_files})
	source_group("Header Files\\gmodels"	FILES ${gmodels_header_files})
	source_group("Header Files\\gproc"		FILES ${gproc_header_files})
	source_group("Header Files\\gprod"		FILES ${gprod_header_files})
	source_group("Header Files\\gset"		FILES ${gset_header_files})
	source_group("Header Files\\gutils"		FILES ${gutils_header_files})
	source_group("Header Files\\newmat"	    FILES ${newmat_header_files})
	source_group("Header Files\\pugixml"	FILES ${pugixml_header_files})
	
	source_group("Source Files\\gall"		FILES ${gall_source_files})
	source_group("Source Files\\gcoders"	FILES ${gcoders_source_files})
	source_group("Source Files\\gdata"		FILES ${gdata_source_files})
	source_group("Source Files\\gio"		FILES ${gio_source_files})
	source_group("Source Files\\gmodels"	FILES ${gmodels_source_files})
	source_group("Source Files\\gproc"		FILES ${gproc_source_files})
	source_group("Source Files\\gprod"		FILES ${gprod_source_files})
	source_group("Source Files\\gset"		FILES ${gset_source_files})
	source_group("Source Files\\gutils"		FILES ${gutils_source_files})
	source_group("Source Files\\newmat"	    FILES ${newmat_source_files})
	source_group("Source Files\\pugixml"	FILES ${pugixml_source_files})
else()
	message(STATUS "For Linux / unix, there is no need to group so detailed")
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Linux")
	add_compile_options(-O)
	add_compile_options(-pthread)
	add_compile_options(-w)
	add_compile_options(-m64)
	add_compile_options(-lz)
	add_compile_options(-lstdc++)
elseif(CMAKE_SYSTEM_NAME MATCHES "Darwin")
	add_compile_options(-g)
	add_compile_options(-O2)
	add_compile_options(-Wall)
	add_compile_options(-pthread)
endif()

include(CheckCXXCompilerFlag)
CHECK_CXX_COMPILER_FLAG("-std=c++11" COMPILER_SUPPORTS_CXX11)
CHECK_CXX_COMPILER_FLAG("-std=c++0x" COMPILER_SUPPORTS_CXX0X)
if(COMPILER_SUPPORTS_CXX11)
	set(CMAKE_CXX_STANDARD 11)	
	set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++11 -pthread")
elseif(COMPILER_SUPPORTS_CXX0X)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++0x -pthread")
else()
        message(STATUS "The compiler ${CMAKE_CXX_COMPILER} has no C++11 support. Please use a different C++ compiler.")
endif()


set(EXECUTABLE_OUTPUT_PATH ${ROOT}/build/Bin)
set(CMAKE_DEBUG_POSTFIX "d")
set(CMAKE_RELEASE_POSTFIX "")
set(CMAKE_RELWITHDEBINFO_POSTFIX "rd")
set(CMAKE_MINSIZEREL_POSTFIX "s")

#Choose different compilation configurations according to VS compilation
if(CMAKE_BUILD_TYPE MATCHES "Release")
	set(CMAKE_BUILD_POSTFIX "${CMAKE_RELEASE_POSTFIX}") 
elseif(CMAKE_BUILD_TYPE MATCHES "Debug")
	set(CMAKE_BUILD_POSTFIX "${CMAKE_DEBUG_POSTFIX}") 
elseif(CMAKE_BUILD_TYPE MATCHES "RelWithDebInfo")
	set(CMAKE_BUILD_POSTFIX "${CMAKE_RELWITHDEBINFO_POSTFIX}")
elseif(CMAKE_BUILD_TYPE MATCHES "MinSizeRel")
	set(CMAKE_BUILD_POSTFIX "${CMAKE_MINSIZEREL_POSTFIX}")
else()
	set(CMAKE_BUILD_POSTFIX "")
endif()	


add_executable(GREAT-PreEdit ${ROOT}/app/great_turboedit.cpp ${header_files} ${source_files})




	
