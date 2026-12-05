.section .rodata
.global terminus_psf_start
.global terminus_psf_end
terminus_psf_start:
    .incbin "assets/fonts/Terminus16.psf"
terminus_psf_end:
.section .note.GNU-stack,"",@progbits
