# hcCore.mk: what a Makefile that uses hcCore needs of it. Set CORE to the directory hcCore is in
# (extern/hcCore in a project, . in hcCore itself) before including it.
CORE_DEFINES := -DhcFloat=double
CORE_SRCS    := $(CORE)/engine/hcTools.cpp $(CORE)/engine/hcTime.cpp $(CORE)/engine/math/hcGraph.cpp                 $(CORE)/engine/hcCSP.cpp $(CORE)/engine/hcSink.cpp
