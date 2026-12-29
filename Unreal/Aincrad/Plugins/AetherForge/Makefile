CXX ?= c++
CC ?= cc
ARCH ?= $(shell uname -m)
BUILD ?= build/$(ARCH)-simd$(SIMD)
SIMD ?= 1
CORE := Core SDFExpr MeshBuffer GeoSynth Contour Surface Capelet Figure Texture Recipe Api Cpu
EXPORT := Render Export
FLAGS := -std=c++20 -O3 -ffp-contract=off -fno-fast-math -pthread -Wall -Wextra -MMD -MP
INCLUDES := -ICoreLib/include -IExamples -I../../Source/Aincrad/Wear
ifeq ($(SIMD),1)
ifneq (,$(filter arm64 aarch64,$(ARCH)))
CORE += TextureNeon
INCLUDES += -DAF_NEON_BACKEND
else ifneq (,$(filter x86_64 amd64 AMD64,$(ARCH)))
CORE += TextureAvx
INCLUDES += -DAF_AVX_BACKEND
$(BUILD)/TextureAvx.o: FLAGS += -mavx2
endif
endif
OBJ := $(addprefix $(BUILD)/,$(addsuffix .o,$(CORE)))
IO := $(addprefix $(BUILD)/,$(addsuffix .o,$(EXPORT)))
LIB := $(BUILD)/libCoreLib.a
.PHONY: all verify
all: $(BUILD)/af_cloth $(BUILD)/af_character_tests $(BUILD)/af_character $(BUILD)/af_bench $(BUILD)/af_tests $(BUILD)/af_c_test $(BUILD)/af_inspect $(BUILD)/af_scope_tests $(BUILD)/af_agent
$(BUILD):
	mkdir -p "$@"
$(BUILD)/%.o: CoreLib/src/%.cpp | $(BUILD)
	$(CXX) $(FLAGS) $(EXTRA) $(INCLUDES) -c $< -o "$@"
$(BUILD)/%.o: Tools/%.cpp | $(BUILD)
	$(CXX) $(FLAGS) $(EXTRA) $(INCLUDES) -c $< -o "$@"
$(BUILD)/%Tests.o: Tests/%Tests.cpp | $(BUILD)
	$(CXX) $(FLAGS) $(EXTRA) $(INCLUDES) -c $< -o "$@"
$(BUILD)/ApiTest.o: Tests/ApiTest.c | $(BUILD)
	$(CC) -std=c11 -O2 -Wall $(EXTRA) $(INCLUDES) -c $< -o "$@"
$(LIB): $(OBJ)
	$(AR) rcs "$@" $^
$(BUILD)/af_scope_tests: $(BUILD)/ScopeTests.o $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_agent: $(BUILD)/Agent.o $(IO) $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_tests: $(BUILD)/CoreTests.o $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_c_test: $(BUILD)/ApiTest.o $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_character_tests: $(BUILD)/CharacterTests.o $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
# The live character and AF garment solver are built as one pair.
$(BUILD)/af_cloth: ../../Validation/Atelier/Residents/Clay/ScaleCloth.cpp | $(BUILD)
	$(CXX) $(FLAGS) $(EXTRA) -I../../Source/Aincrad -DAINCRAD_VISIONOS=1 $< -o "$@"
$(BUILD)/af_character: $(BUILD)/Character.o $(IO) $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_bench: $(BUILD)/Bench.o $(IO) $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
$(BUILD)/af_inspect: $(BUILD)/Inspect.o $(IO) $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
verify: all
	"$(BUILD)/af_character_tests"
	"$(BUILD)/af_scope_tests"
	"$(BUILD)/af_tests"
	"$(BUILD)/af_c_test"
	"$(BUILD)/af_bench" --mode mesh --reps 5 --strict 1
	"$(BUILD)/af_bench" --mode texture --reps 3
-include $(wildcard $(BUILD)/*.d)
$(BUILD)/af_wayfinder: $(BUILD)/Wayfinder.o $(IO) $(LIB)
	$(CXX) -pthread $(EXTRA) $^ -o "$@"
