set -e; D=../to-ipod/EFI/BOOT; cp nano.cfg $D/; grub2-script-check $D/nano.cfg
grub2-mkimage -O x86_64-efi -c embed.cfg -p /EFI/BOOT -o $D/BOOTX64.EFI part_msdos part_gpt part_apple fat iso9660 udf loopback search search_fs_file search_fs_uuid search_label probe regexp configfile normal test echo read linux chain boot all_video efi_gop efi_uga gfxterm font ls cat halt reboot minicmd squash4 ext2 xfs gzio sleep true ntfs loadenv
ls -l $D
