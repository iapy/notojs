find_package(Boost CONFIG REQUIRED COMPONENTS unit_test_framework)

file(GLOB SRC
    jstest.cpp
    test_application.cpp
    test_assert.cpp
    test_async.cpp
    test_client.cpp
    test_compile.cpp
    test_css.cpp
    test_crypto.cpp
    test_custom.cpp
    test_db.cpp
    test_doc.cpp
    test_dollar.cpp
    test_html.cpp
    test_html_ext.cpp
    test_engine.cpp
    test_errors.cpp
    test_export.cpp
    test_extend.cpp
    test_fdata.cpp
    test_fs.cpp
    test_functor.cpp
    test_getter.cpp
    test_global.cpp
    test_handle.cpp
    test_httpdata.cpp
    test_import.cpp
    test_interface.cpp
    test_intern.cpp
    test_jsdict.cpp
    test_layout.cpp
    test_lmdb.cpp
    test_method.cpp
    test_mixin.cpp
    test_noto.cpp
    test_notojs.cpp
    test_primitive.cpp
    test_printable.cpp
    test_render.cpp
    test_router.cpp
    test_search.cpp
    test_server.cpp
    test_setter.cpp
    test_simple.cpp
    test_static.cpp
    test_struct.cpp
    test_storage.cpp
    test_template.cpp
    test_validate.cpp
    test_vararg.cpp
    test_xml.cpp
    test_xpath.cpp
    test_yaml.cpp
)

if(libzip_FOUND)
list(APPEND SRC test_zip.cpp)
endif()

if(ZLIB_FOUND)
list(APPEND SRC test_gzip.cpp)
endif()

add_executable(jstest ${SRC})
target_compile_features(jstest PUBLIC cxx_std_17)
target_compile_definitions(jstest PRIVATE -DNOTOJS_TEST)
target_compile_definitions(jstest PRIVATE -DTEST_SERVER_PORT=58342)
target_compile_definitions(jstest PRIVATE -DCMAKE_CURRENT_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
target_compile_definitions(jstest PRIVATE -DCMAKE_CURRENT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(jstest PRIVATE NOTOJS_DOC_SUITE="$<TARGET_FILE:doc>")

add_dependencies(jstest quickjs doc)
target_link_options(jstest PRIVATE -rdynamic)
target_link_libraries(jstest PUBLIC -notojs module script Boost::unit_test_framework)

if(${Boost_VERSION} VERSION_GREATER_EQUAL "1.84")
target_link_libraries(jstest PRIVATE Boost::process)
endif()

add_test(NAME jstest COMMAND $<TARGET_FILE:jstest>)

notojs_plugin(plugin    NOINSTALL)
notojs_module(async     NOINSTALL)
notojs_module(core      NOINSTALL)
notojs_module(custom    NOINSTALL)
notojs_module(db        NOINSTALL)
notojs_module(errors    NOINSTALL)
notojs_module(extend    NOINSTALL)
notojs_module(fdata     NOINSTALL)
notojs_module(fs        NOINSTALL)
notojs_module(functor   NOINSTALL)
notojs_module(getter    NOINSTALL)
notojs_module(global    NOINSTALL)
notojs_module(interface NOINSTALL)
notojs_module(intern    NOINSTALL)
notojs_module(jsdict    NOINSTALL)
notojs_module(method    NOINSTALL)
notojs_module(mixin     NOINSTALL)
notojs_module(primitive NOINSTALL)
notojs_module(printable NOINSTALL)
notojs_module(setter    NOINSTALL)
notojs_module(simple    NOINSTALL)
notojs_module(static    NOINSTALL)
notojs_module(storage   NOINSTALL)
notojs_module(struct    NOINSTALL)
notojs_module(validate  NOINSTALL)
notojs_module(vararg    NOINSTALL)

target_include_directories(plugin PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/lmdb/libraries/liblmdb)
target_include_directories(db PRIVATE
    ${CMAKE_SOURCE_DIR}/lib/lmdb/libraries/liblmdb)
