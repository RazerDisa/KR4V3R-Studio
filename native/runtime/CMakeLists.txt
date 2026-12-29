add_executable(studio-runtime main.cpp)
target_compile_features(studio-runtime PRIVATE cxx_std_20)
target_compile_definitions(studio-runtime PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_compile_options(studio-runtime PRIVATE /utf-8 /EHsc)
target_link_libraries(studio-runtime PRIVATE Qt6::Core Qt6::Network crypt32 winhttp user32)
install(TARGETS studio-runtime RUNTIME DESTINATION bin/64bit COMPONENT Runtime)
# The OBS plugin classifier treats "backend.dll" as a debug suffix.
# Install Schannel explicitly beside the shared Qt runtime for both Studio and Link.
install(FILES "$<TARGET_FILE_DIR:Qt6::Core>/../plugins/tls/qschannelbackend$<$<CONFIG:Debug>:d>.dll"
        DESTINATION bin/64bit/tls COMPONENT Runtime)
