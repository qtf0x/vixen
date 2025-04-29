add_executable(kit main.cpp)
target_compile_features(kit PRIVATE cxx_std_23)

target_link_libraries(kit PRIVATE libvixen)
