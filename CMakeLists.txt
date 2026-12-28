if(CONFIG_CYBERPUNK_OLED_ANIM)
  target_sources(app PRIVATE
    src/cyberpunk_frames.c
    src/cyberpunk_status_screen.c
  )
endif()
