# The entry point only. Everything else is the qareen component, so the tree can
# be read as a platform with a thin app_main rather than one directory of
# everything.
idf_component_register(SRCS "main.c" INCLUDE_DIRS "." REQUIRES qareen)
