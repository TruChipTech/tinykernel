# TinyKernel top-level makefile
#
#   make list                    list projects
#   make <project>               build a project        (same as make PROJECT=<project>)
#   make <project>-test          build the self-test variant of a project
#   make PROJECT=<p> run         build and boot in QEMU (interactive shell)
#   make PROJECT=<p>-test run    build and run the self tests in QEMU
#   make test                    build + run the self tests of every QEMU project
#   make all                     build every project
#   make clean                   remove out/

-include local.mk

PROJECTS := $(sort $(basename $(notdir $(wildcard project/*.mk))))
PROJECT_GOALS := $(filter $(PROJECTS) $(addsuffix -test,$(PROJECTS)),$(MAKECMDGOALS))

ifneq ($(PROJECT_GOALS),)
# a project name was given as a goal: re-invoke with PROJECT set
.PHONY: $(PROJECT_GOALS)
$(PROJECT_GOALS):
	@$(MAKE) --no-print-directory PROJECT=$@
else ifneq ($(PROJECT),)
.DEFAULT_GOAL := build
include build/engine.mk
else
.DEFAULT_GOAL := help
.PHONY: help list all test clean
help:
	@sed -n '2,11p' Makefile | sed 's/^# \{0,1\}//'
	@echo; echo "projects:"; for p in $(PROJECTS); do echo "  $$p"; done
list:
	@for p in $(PROJECTS); do echo $$p; done
all:
	@set -e; for p in $(PROJECTS); do $(MAKE) --no-print-directory PROJECT=$$p; done
test:
	@python3 scripts/run-tests.py $(TESTS)
clean:
	rm -rf out
endif
