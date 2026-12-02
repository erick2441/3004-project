all:
	mkdir -p out
	cd out && qmake ../DragonEndPOS.pro && make
	cd out && ./DragonEndPOS
