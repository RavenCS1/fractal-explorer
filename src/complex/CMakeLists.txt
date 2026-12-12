add_library(fe_complex STATIC
    ComplexView.cpp
    Palette.cpp
    ComplexRenderer.cpp
    MandelbrotRenderer.cpp
    JuliaRenderer.cpp
    BurningShipRenderer.cpp
    MultibrotRenderer.cpp
)
target_link_libraries(fe_complex PUBLIC fe_core PRIVATE ImGui-SFML::ImGui-SFML)
fe_setup_target(fe_complex)
