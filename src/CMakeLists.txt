file(GLOB_RECURSE HEADER_FILES
	"*.hpp"
	"*.h")

file(GLOB_RECURSE SOURCE_FILES
	"*.cpp"
	"*.c")

file(GLOB_RECURSE RESOURCES_FILES
	"*.rc"
	"*.ico")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Header Files" FILES ${HEADER_FILES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Source Files" FILES ${SOURCE_FILES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX "Resources Files" FILES ${RESOURCES_FILES})

if (NOT ANDROID)
add_executable(${PROJECT_NAME} ${HEADER_FILES} ${SOURCE_FILES} ${RESOURCES_FILES})
target_include_directories(${PROJECT_NAME} PUBLIC ${OPENAL_INCLUDE_DIR})
set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    WIN32_EXECUTABLE TRUE
)
target_link_libraries(${PROJECT_NAME}
	SDL2::SDL2
	ZLIB::ZLIB
	OpenAL::OpenAL
	OpenGL::GL
	${HASH_LIBRARY_TGT_NAME})
else ()
	include_directories("${CMAKE_CURRENT_SOURCE_DIR}/glad")
	add_library(${PROJECT_NAME} SHARED ${HEADER_FILES} ${SOURCE_FILES})
	target_link_libraries(${PROJECT_NAME} PRIVATE ${HASH_LIBRARY_TGT_NAME})
	# ASTC textures on the OpenGL ES 3.2 path (GLAstc.cpp, AstcTextureCache.cpp): the app's astc-encoder (astcencsources)
	if (NOT TARGET astctex)
		message(FATAL_ERROR "${PROJECT_NAME}: the astctex target (app/src/main/jni/astcencsources) is missing")
	endif ()
	target_compile_definitions(${PROJECT_NAME} PRIVATE RPG_ASTC=1)
	target_link_libraries(${PROJECT_NAME} PRIVATE astctex)
endif ()

