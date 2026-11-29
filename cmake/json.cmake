include(FetchContent)

message(STATUS "Setting up nlohmann::json")
FetchContent_Declare(json URL https://github.com/nlohmann/json/archive/v3.12.0.zip)
option(JSON_MultipleHeaders "Disable nlohmann JSON multi header default." OFF)
FetchContent_MakeAvailable(json)