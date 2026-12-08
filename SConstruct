import os

env = Environment(ENV=os.environ, TARGET_ARCH="x86_64")

if env["CC"] == "cl":
    env.Append(CXXFLAGS=["/std:c++17", "/EHsc", "/O2", "/W4", "/openmp"])
else:
    env.Append(CXXFLAGS=["-std=c++17", "-O2", "-Wall", "-fopenmp"])
    env.Append(LINKFLAGS=["-fopenmp"])

env.Append(CPPPATH=["core"])

core_sources = Glob("core/*.cpp")
test_sources = Glob("core/tests/*.cpp")

tests = env.Program("build/core_tests", core_sources + test_sources)
env.Alias("tests", tests)
Default(tests)
