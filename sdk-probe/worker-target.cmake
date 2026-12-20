# Include after the validated probe and native zlib linkage. The same SDKlib
# objects are reused. No new package or third-party source is introduced.
add_executable(megafish-sdk-worker worker.cpp)
target_link_libraries(megafish-sdk-worker PRIVATE MEGA::SDKlib)
set_target_properties(megafish-sdk-worker PROPERTIES SKIP_BUILD_RPATH TRUE INSTALL_RPATH "")
