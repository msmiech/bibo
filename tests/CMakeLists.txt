# Catch2: test framework (https://github.com/catchorg/Catch2)
FetchContent_Declare(Catch2
	URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz
	URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
	SYSTEM)
FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(bibo_tests
	TestSupport.cpp
	TestSupport.hpp
	# Game logic, no assets or graphics card needed
	unit/AchievementsTest.cpp
	unit/AnimalMotionTest.cpp
	unit/AnimalsTest.cpp
	unit/AnimationTest.cpp
	unit/CharacterControllerTest.cpp
	unit/CrystalTest.cpp
	unit/DayCycleTest.cpp
	unit/DemoScriptTest.cpp
	unit/EffectsTest.cpp
	unit/EncountersTest.cpp
	unit/FoliageTest.cpp
	unit/FramePacerTest.cpp
	unit/FramePoolTest.cpp
	unit/FurTest.cpp
	unit/GameRulesTest.cpp
	unit/GroundFogTest.cpp
	unit/HoneycombsTest.cpp
	unit/HudTest.cpp
	unit/InputTest.cpp
	unit/MathTest.cpp
	unit/MusicDirectorTest.cpp
	unit/MusicMixTest.cpp
	unit/MusicTest.cpp
	unit/MusicTracksTest.cpp
	unit/OpeningQuestTest.cpp
	unit/OpenSeaTest.cpp
	unit/PhysicsWorldTest.cpp
	unit/QuestTest.cpp
	unit/RagdollTest.cpp
	unit/SalmonQuestTest.cpp
	unit/SettingsTest.cpp
	unit/StonesQuestTest.cpp
	unit/TextureGeneratorTest.cpp
	unit/ViewFrustumTest.cpp
	unit/WaterTest.cpp
	unit/WildlifeTest.cpp
	unit/WorldUnitTest.cpp
	# Content of the asset files, no graphics card needed
	assets/AnimalsTrackTest.cpp
	assets/AssetFilesTest.cpp
	assets/BearCharacterTest.cpp
	assets/BearModelTest.cpp
	assets/PlacesTest.cpp
	assets/TrackAssetTest.cpp
	assets/TrackLayoutTest.cpp
	assets/TrackPhysicsTest.cpp
	assets/WorldTest.cpp
	# Need an OpenGL 4.3 context, skipped if there is none (e.g. no display)
	gl/AdventureTest.cpp
	gl/CameraTest.cpp
	gl/ControlsTest.cpp
	gl/GroundFogRenderTest.cpp
	gl/MenuTest.cpp
	gl/ModelTest.cpp
	gl/RendererTest.cpp
	gl/RenderUtilTest.cpp
	gl/SceneTest.cpp
	gl/ShaderTest.cpp
	gl/TextureTest.cpp
	gl/WorldRenderTest.cpp)

target_include_directories(bibo_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(bibo_tests PRIVATE bibo_core Catch2::Catch2WithMain)
# The tests read the assets directly from the source tree
target_compile_definitions(bibo_tests PRIVATE BIBO_ASSET_DIR="${PROJECT_SOURCE_DIR}")
bibo_enable_warnings(bibo_tests)

# Every test case is a separate CTest test; the Catch2 tags (e.g. [physics], [gl]) become CTest labels.
# Tests that are skipped (e.g. no OpenGL 4.3) are reported as skipped, not as passed or failed.
catch_discover_tests(bibo_tests
	DISCOVERY_MODE PRE_TEST
	ADD_TAGS_AS_LABELS)
