if(CONFIG_CYBERPUNK_OLED_ANIM)
  target_sources(app PRIVATE
    src/cyberpunk_frames.c
    src/cyberpunk_status_screen.c
  )
endif()

if(CONFIG_BONGO_OLED_ANIM)
  target_sources(app PRIVATE
    src/bongo_frames.c
    src/bongo_status_screen.c
  )
endif()

if(CONFIG_FENDA_OLED_ANIM)
  target_sources(app PRIVATE
    src/fenda_frames.c
    src/fenda_status_screen.c
  )
endif()

if(CONFIG_CYBERHUD_OLED_ANIM)
  target_sources(app PRIVATE
    src/hud_banner_frames.c
    src/cyberhud_status_screen.c
  )
endif()
