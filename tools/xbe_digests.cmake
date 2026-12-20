# Writes OUT, a header naming the default.xbe this exe is built for: its title ID and, for each section, its name,
# raw size and the SHA-1 digest the XBE stores for it. src/game_disc.c checks the player's default.xbe against these
# before the game starts (#35). Only digests, names and sizes go in: no key, no header bytes, no section contents.
#
#   cmake -DXBE=assets/default.xbe -DOUT=<header> -P tools/xbe_digests.cmake
#
# With no XBE (a build with no game, such as CI's checks), the table is empty and the exe skips the check.

function(u32 out off)
    file(READ "${XBE}" h OFFSET ${off} LIMIT 4 HEX)
    string(SUBSTRING "${h}" 0 2 b0)
    string(SUBSTRING "${h}" 2 2 b1)
    string(SUBSTRING "${h}" 4 2 b2)
    string(SUBSTRING "${h}" 6 2 b3)
    math(EXPR v "0x${b3}${b2}${b1}${b0}")
    set(${out} ${v} PARENT_SCOPE)
endfunction()

set(text "/* Written by tools/xbe_digests.cmake from the default.xbe this exe was built from. */\n")
if(NOT EXISTS "${XBE}")
    string(APPEND text "#define UCC2_XBE_TITLE_ID 0u\n#define UCC2_XBE_SECTIONS 0\n"
                       "static const struct ucc2_xbe_section ucc2_xbe_sections[1];\n")
else()
    file(READ "${XBE}" magic OFFSET 0 LIMIT 4 HEX)
    if(NOT magic STREQUAL "58424548")   # "XBEH"
        message(FATAL_ERROR "${XBE} is not an XBE")
    endif()
    u32(base 260)        # 0x104 base address
    u32(cert 280)        # 0x118 certificate address
    u32(count 284)       # 0x11C number of sections
    u32(headers 288)     # 0x120 section headers address
    math(EXPR cert_off "${cert} - ${base} + 8")
    u32(title ${cert_off})
    math(EXPR title_hex "${title}" OUTPUT_FORMAT HEXADECIMAL)
    string(APPEND text "#define UCC2_XBE_TITLE_ID ${title_hex}u\n#define UCC2_XBE_SECTIONS ${count}\n"
                       "static const struct ucc2_xbe_section ucc2_xbe_sections[${count}] = {\n")
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        math(EXPR hdr "${headers} - ${base} + ${i} * 56")
        math(EXPR at "${hdr} + 16")
        u32(rsize ${at})
        math(EXPR at "${hdr} + 20")
        u32(name_va ${at})
        math(EXPR name_off "${name_va} - ${base}")
        file(READ "${XBE}" name_hex OFFSET ${name_off} LIMIT 16 HEX)
        set(name "")
        foreach(j RANGE 0 30 2)
            string(SUBSTRING "${name_hex}" ${j} 2 c)
            if(c STREQUAL "00")
                break()
            endif()
            math(EXPR code "0x${c}")
            string(ASCII ${code} ch)
            string(APPEND name "${ch}")
        endforeach()
        math(EXPR at "${hdr} + 36")
        file(READ "${XBE}" digest OFFSET ${at} LIMIT 20 HEX)
        string(REGEX REPLACE "(..)" "0x\\1," bytes "${digest}")
        string(APPEND text "    {\"${name}\", ${rsize}u, {${bytes}}},\n")
    endforeach()
    string(APPEND text "};\n")
endif()

if(EXISTS "${OUT}")
    file(READ "${OUT}" old)
endif()
if(NOT old STREQUAL text)
    file(WRITE "${OUT}" "${text}")
endif()
