# Run on a PC with the Microsoft GDK installed, after putting the built files in .\dist
# Open "Gaming Command Prompt" so makepkg is on PATH
makepkg genmap /f layout.xml /d dist
makepkg pack /f layout.xml /d dist /pd out /pc
