# INFO: Fills in offline.js: the files of the page, and a version made from what is in them.
file(GLOB_RECURSE files RELATIVE ${SITE} ${SITE}/*)
list(REMOVE_ITEM files offline.js sitemap.xml)
list(SORT files)

foreach(file ${files})
    file(SHA256 ${SITE}/${file} hash)
    string(APPEND contents "${file} ${hash}\n")
endforeach()
string(SHA256 VERSION "${contents}")
string(SUBSTRING ${VERSION} 0 12 VERSION)

list(TRANSFORM files PREPEND "./")
list(TRANSFORM files REPLACE "index\\.html$" "")
list(JOIN files " " FILES)
configure_file(${CMAKE_CURRENT_LIST_DIR}/offline.js ${SITE}/offline.js @ONLY)
