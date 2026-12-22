# Chép macro.txt mẫu, nhưng không ghi đè danh sách người dùng đã sửa
if(NOT EXISTS "${DEST}")
  configure_file("${SOURCE}" "${DEST}" COPYONLY)
endif()
