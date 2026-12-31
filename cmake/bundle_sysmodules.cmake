# Copies the shared agent `make agent` prepared (tools/carry_agent.py:
# exefs.nsp and its version.txt, which says which boreale-link it is) into the
# romfs, as sysmodules/agent/: what the kit's Components screen installs from
# (boreale-kit's util/sysmodule). An agent not prepared (the desktop and web
# builds, a checkout without devkitPro) is left out: the screen then says so.
# A Switch 2 build (SKIP_AGENT) has no sysmodule: it takes the agent's kaiHEN
# plugin instead (`make switch2`: tools/carry_agent.py --switch2), as
# sysmodules/agent-switch2/ (boreale-kit's util/kaihen_plugin).
#   cmake -DAGENT=<its folder> -DDEST=… -P bundle_sysmodules.cmake
if (SKIP_AGENT)
    set(plugin "${AGENT}-switch2")
    if (EXISTS "${plugin}/boreale-link.nso" AND EXISTS "${plugin}/version.txt")
        file(GLOB carried "${plugin}/*")
        file(COPY ${carried} DESTINATION "${DEST}/agent-switch2")
        message(STATUS "romfs: the agent's kaiHEN plugin")
    endif ()
    return()
endif ()
if (EXISTS "${AGENT}/exefs.nsp" AND EXISTS "${AGENT}/version.txt")
    file(COPY "${AGENT}/exefs.nsp" "${AGENT}/version.txt" DESTINATION "${DEST}/agent")
    message(STATUS "romfs: sysmodule agent")
endif ()
