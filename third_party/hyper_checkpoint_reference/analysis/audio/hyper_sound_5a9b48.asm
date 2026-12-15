005a9b28 ld.b $w0, -0x4e($zero)
005a9b2c aver_u.h $w0, $w0, $w17
005a9b30 xori.b $w0, $w0, 0xb0
005a9b34 addiu $sp, $sp, 0x50
005a9b38 jr $ra
005a9b3c nop 
005a9b40 addiu $sp, $sp, -0x10
005a9b44 sd $ra, ($sp)
005a9b48 lui $v1, 0xbe
005a9b4c lbu $v1, 0x1f($v1)
005a9b50 andi $v1, $v1, 0xff
005a9b54 bnez $v1, 0x5a9c8c
005a9b58 nop 
005a9b5c lui $v0, 0xbe
005a9b60 lbu $v0, 7($v0)
005a9b64 andi $v0, $v0, 0xff
005a9b68 sll $v1, $v0, 8
005a9b6c lui $v0, 0xbe
005a9b70 lbu $v0, 9($v0)
005a9b74 andi $v0, $v0, 0xff
005a9b78 or $v0, $v1, $v0
005a9b7c andi $v1, $v0, 0xffff
005a9b80 lui $v0, 0xb6
005a9b84 sh $v1, 0x7bd0($v0)
005a9b88 lui $v0, 0xbe
005a9b8c lbu $v0, 1($v0)
005a9b90 andi $v0, $v0, 0xff
005a9b94 sll $v1, $v0, 8
005a9b98 lui $v0, 0xbe
005a9b9c lbu $v0, 3($v0)
005a9ba0 andi $v0, $v0, 0xff
005a9ba4 or $v0, $v1, $v0
005a9ba8 andi $v1, $v0, 0xffff
005a9bac lui $v0, 0xb6
005a9bb0 sh $v1, 0x7bd2($v0)
005a9bb4 lui $v0, 0xbe
005a9bb8 lbu $v1, 5($v0)
005a9bbc lui $v0, 0xb6
005a9bc0 sb $v1, 0x7bd4($v0)
005a9bc4 lui $v0, 0xbe
005a9bc8 lbu $v1, 0xd($v0)
005a9bcc lui $v0, 0xb6
005a9bd0 sb $v1, 0x7bd5($v0)
005a9bd4 lui $v0, 0xbe
005a9bd8 lbu $v1, 0xf($v0)
005a9bdc lui $v0, 0xb6
005a9be0 sb $v1, 0x7bd6($v0)
005a9be4 lui $v0, 0xbe
005a9be8 lbu $v1, 0x11($v0)
005a9bec lui $v0, 0xb6
005a9bf0 sb $v1, 0x7bd7($v0)
005a9bf4 lui $v0, 0xbe
005a9bf8 lbu $v0, 0x17($v0)
005a9bfc andi $v0, $v0, 0xff
005a9c00 sll $v1, $v0, 8
005a9c04 lui $v0, 0xbe
005a9c08 lbu $v0, 0x19($v0)
005a9c0c andi $v0, $v0, 0xff
005a9c10 or $v0, $v1, $v0
005a9c14 andi $v1, $v0, 0xffff
005a9c18 lui $v0, 0xb6
005a9c1c sh $v1, 0x7bda($v0)
005a9c20 lui $v0, 0xbe
005a9c24 lbu $v0, 0x13($v0)
005a9c28 andi $v0, $v0, 0xff
005a9c2c sll $v1, $v0, 8
005a9c30 lui $v0, 0xbe
005a9c34 lbu $v0, 0x15($v0)
005a9c38 andi $v0, $v0, 0xff
005a9c3c or $v0, $v1, $v0
005a9c40 andi $v1, $v0, 0xffff
005a9c44 lui $v0, 0xb6
005a9c48 sh $v1, 0x7bd8($v0)
005a9c4c lui $v0, 0xb6
005a9c50 lhu $v0, 0x7bd2($v0)
005a9c54 andi $v1, $v0, 0xffff
005a9c58 ori $v0, $zero, 0xff00
005a9c5c slt $v0, $v1, $v0
005a9c60 bnez $v0, 0x5a9c78
005a9c64 nop 
005a9c68 jal 0x5a9ca0
005a9c6c nop 
005a9c70 b 0x5a9c80
005a9c74 nop 
005a9c78 jal 0x5aa0e0
005a9c7c nop 
005a9c80 addiu $a0, $zero, 0xff
005a9c84 lui $v1, 0xbe
005a9c88 sb $a0, 0x1f($v1)
005a9c8c ld $ra, ($sp)
005a9c90 addiu $sp, $sp, 0x10
005a9c94 jr $ra
005a9c98 nop 
005a9c9c nop 
005a9ca0 addiu $sp, $sp, -0x60
005a9ca4 sd $ra, 0x50($sp)
005a9ca8 ext $s4, $sp, 1, 1
005a9cac dpa.w.ph $ac0, $sp, $s3
005a9cb0 .byte 0x20, 0x00, 0xb2, 0x7f
005a9cb4 addu.qb $zero, $sp, $s1
005a9cb8 ext $s0, $sp, 0, 1
005a9cbc lui $v1, 0xb6
005a9cc0 lhu $v1, 0x7bd2($v1)
005a9cc4 andi $v1, $v1, 0xffff
005a9cc8 lui $at, 0xffff
005a9ccc ori $at, $at, 0x100
005a9cd0 addu $v1, $v1, $at
005a9cd4 sltiu $at, $v1, 0xe
005a9cd8 beqz $at, 0x5a9cfc
005a9cdc nop 
005a9ce0 lui $a0, 0xb6
005a9ce4 addiu $a0, $a0, 0x71c0
005a9ce8 sll $v1, $v1, 2
005a9cec addu $v1, $v1, $a0
005a9cf0 lw $v1, ($v1)
005a9cf4 jr $v1
005a9cf8 nop 
005a9cfc jal 0x155a90
005a9d00 nop 
005a9d04 b 0x5a9f70
005a9d08 nop 
005a9d0c lui $v1, 0xb6
005a9d10 lhu $v1, 0x7bd0($v1)
005a9d14 andi $a0, $v1, 0xffff
005a9d18 addiu $v1, $zero, 0xf
005a9d1c beq $a0, $v1, 0x5a9d74
005a9d20 nop 
005a9d24 addiu $v1, $zero, 0xe
005a9d28 beq $a0, $v1, 0x5a9d68
005a9d2c nop 
005a9d30 addiu $v1, $zero, 0xc
005a9d34 beq $a0, $v1, 0x5a9d68
005a9d38 nop 
005a9d3c addiu $v1, $zero, 0xd
005a9d40 beq $a0, $v1, 0x5a9d5c
005a9d44 nop 
005a9d48 addiu $v1, $zero, 0xb
005a9d4c beq $a0, $v1, 0x5a9d5c
005a9d50 nop 
005a9d54 b 0x5a9d7c
005a9d58 nop 
005a9d5c move $s1, $zero
005a9d60 b 0x5a9d84
005a9d64 nop 
005a9d68 addiu $s1, $zero, 1
005a9d6c b 0x5a9d84
005a9d70 nop 
005a9d74 b 0x5a9f70
005a9d78 nop 
005a9d7c b 0x5a9f70
005a9d80 nop 
005a9d84 lui $v1, 0x1a
005a9d88 lw $v1, -0x1bc0($v1)
005a9d8c addu $v1, $v1, $s1
005a9d90 lb $v1, 0x39($v1)
005a9d94 dsll32 $s2, $v1, 0x18
005a9d98 dsra32 $s2, $s2, 0x18
005a9d9c bltz $s2, 0x5a9f70
005a9da0 nop 
005a9da4 addiu $s4, $s1, 2
005a9da8 lui $v0, 0xb6
005a9dac lhu $v0, 0x7bd0($v0)
005a9db0 andi $v0, $v0, 0xffff
005a9db4 slti $at, $v0, 0xd
005a9db8 beqz $at, 0x5a9ddc
005a9dbc nop 
005a9dc0 lui $v0, 0x5d
005a9dc4 addiu $v0, $v0, 0x43a0
005a9dc8 addu $v0, $v0, $s2
005a9dcc lbu $v0, ($v0)
005a9dd0 andi $s3, $v0, 0xff
005a9dd4 b 0x5a9df0
005a9dd8 nop 
005a9ddc lui $v0, 0x5d
005a9de0 addiu $v0, $v0, 0x4380
005a9de4 addu $v0, $v0, $s2
005a9de8 lbu $v0, ($v0)
005a9dec andi $s3, $v0, 0xff
005a9df0 lui $v0, 0xb6
005a9df4 sb $zero, 0x7bd5($v0)
005a9df8 lui $a0, 0xb6
005a9dfc addiu $a0, $a0, 0x7bd0
005a9e00 move $a1, $s4
005a9e04 move $a2, $s3
005a9e08 move $a3, $zero
005a9e0c move $t0, $s1
005a9e10 jal 0x155c60
005a9e14 nop 
005a9e18 b 0x5a9f70
005a9e1c nop 
005a9e20 jal 0x155430
005a9e24 nop 
005a9e28 b 0x5a9f70
005a9e2c nop 
005a9e30 lui $v1, 0xb6
005a9e34 lhu $v1, 0x7bd0($v1)
005a9e38 andi $v1, $v1, 0xffff
005a9e3c blez $v1, 0x5a9f70
005a9e40 nop 
005a9e44 ori $v1, $zero, 0xffff
005a9e48 lui $v0, 0xb6
005a9e4c lhu $v0, 0x7bd0($v0)
005a9e50 andi $v0, $v0, 0xffff
005a9e54 div $zero, $v1, $v0
005a9e58 mflo $s0
005a9e5c lui $v0, 0xb6
005a9e60 lbu $v0, 0x7bd4($v0)
005a9e64 andi $a2, $v0, 0xff
005a9e68 move $a0, $zero
005a9e6c move $a1, $s0
005a9e70 jal 0x155630
005a9e74 nop 
005a9e78 move $a0, $zero
005a9e7c move $a1, $zero
005a9e80 jal 0x155360
005a9e84 nop 
005a9e88 b 0x5a9f70
005a9e8c nop 
005a9e90 lui $v1, 0xb6
005a9e94 lhu $v1, 0x7bd0($v1)
005a9e98 andi $v1, $v1, 0xffff
005a9e9c blez $v1, 0x5a9f70
005a9ea0 nop 
005a9ea4 ori $v1, $zero, 0xffff
005a9ea8 lui $v0, 0xb6
005a9eac lhu $v0, 0x7bd0($v0)
005a9eb0 andi $v0, $v0, 0xffff
005a9eb4 div $zero, $v1, $v0
005a9eb8 mflo $s0
005a9ebc lui $v0, 0xb6
005a9ec0 lbu $v0, 0x7bd4($v0)
005a9ec4 andi $a2, $v0, 0xff
005a9ec8 move $a0, $zero
005a9ecc move $a1, $s0
005a9ed0 jal 0x155630
005a9ed4 nop 
005a9ed8 b 0x5a9f70
005a9edc nop 
005a9ee0 lui $v1, 0xb6
005a9ee4 lhu $v1, 0x7bd0($v1)
005a9ee8 andi $v1, $v1, 0xffff
005a9eec blez $v1, 0x5a9f70
005a9ef0 nop 
005a9ef4 ori $v1, $zero, 0xffff
005a9ef8 lui $v0, 0xb6
005a9efc lhu $v0, 0x7bd0($v0)
005a9f00 andi $v0, $v0, 0xffff
005a9f04 div $zero, $v1, $v0
005a9f08 mflo $s0
005a9f0c move $a0, $s0
005a9f10 jal 0x155ef0
005a9f14 nop 
005a9f18 move $a0, $s0
005a9f1c jal 0x155730
005a9f20 nop 
005a9f24 b 0x5a9f70
005a9f28 nop 
005a9f2c lui $v1, 0xb6
005a9f30 lhu $v1, 0x7bd0($v1)
005a9f34 andi $v1, $v1, 0xffff
005a9f38 blez $v1, 0x5a9f70
005a9f3c nop 
005a9f40 ori $v1, $zero, 0xffff
005a9f44 lui $v0, 0xb6
005a9f48 lhu $v0, 0x7bd0($v0)
005a9f4c andi $v0, $v0, 0xffff
005a9f50 div $zero, $v1, $v0
005a9f54 mflo $s0
005a9f58 move $a0, $s0
005a9f5c jal 0x155e60
005a9f60 nop 
005a9f64 move $a0, $s0
005a9f68 jal 0x1556a0
005a9f6c nop 
005a9f70 ld $ra, 0x50($sp)
005a9f74 xori.b $w1, $w0, 0xb4
005a9f78 .byte 0x30, 0x00, 0xb3, 0x7b
005a9f7c ld.b $w0, -0x4e($zero)
005a9f80 aver_u.h $w0, $w0, $w17
005a9f84 xori.b $w0, $w0, 0xb0
005a9f88 addiu $sp, $sp, 0x60
005a9f8c jr $ra
005a9f90 nop 
005a9f94 nop 
005a9f98 nop 
005a9f9c nop 
005a9fa0 addiu $sp, $sp, -0x10
005a9fa4 addiu $sp, $sp, 0x10
005a9fa8 jr $ra
005a9fac nop 
005a9fb0 addiu $sp, $sp, -0x20
005a9fb4 ext $s0, $sp, 0, 1
005a9fb8 sw $a0, 0x10($sp)
005a9fbc move $s0, $zero
005a9fc0 b 0x5aa000
005a9fc4 nop 
005a9fc8 lw $v1, 0x10($sp)
005a9fcc lui $v0, 0x1a
005a9fd0 lw $v0, -0x1bc0($v0)
005a9fd4 addu $v0, $v0, $s0
005a9fd8 lb $v0, 0x39($v0)
005a9fdc dsll32 $v0, $v0, 0x18
005a9fe0 dsra32 $v0, $v0, 0x18
005a9fe4 bne $v1, $v0, 0x5a9ff8
005a9fe8 nop 
005a9fec move $v0, $s0
005a9ff0 b 0x5aa010
005a9ff4 nop 
005a9ff8 addiu $s0, $s0, 1
005a9ffc nop 
005aa000 slti $v0, $s0, 3
005aa004 bnez $v0, 0x5a9fc8
005aa008 nop 
005aa00c addiu $v0, $zero, -1
005aa010 xori.b $w0, $w0, 0xb0
005aa014 addiu $sp, $sp, 0x20
005aa018 jr $ra
005aa01c nop 
005aa020 addiu $sp, $sp, -0x60
005aa024 sd $ra, 0x10($sp)
005aa028 ext $s0, $sp, 0, 1
005aa02c sw $a0, 0x20($sp)
005aa030 sw $a1, 0x30($sp)
005aa034 sw $a2, 0x40($sp)
005aa038 sw $a3, 0x50($sp)
005aa03c lui $s0, 0x5d
005aa040 addiu $s0, $s0, 0x43c0
005aa044 b 0x5aa0b0
005aa048 nop 
005aa04c lw $v1, 0x20($sp)
005aa050 lb $v0, ($s0)
005aa054 dsll32 $v0, $v0, 0x18
005aa058 dsra32 $v0, $v0, 0x18
005aa05c bne $v1, $v0, 0x5aa0ac
005aa060 nop 
005aa064 lw $v1, 0x30($sp)
005aa068 lb $v0, 1($s0)
005aa06c dsll32 $v0, $v0, 0x18
005aa070 dsra32 $v0, $v0, 0x18
005aa074 bne $v1, $v0, 0x5aa0ac
005aa078 nop 
005aa07c lw $a0, 0x40($sp)
005aa080 lb $v0, 2($s0)
005aa084 dsll32 $a1, $v0, 0x18
005aa088 dsra32 $a1, $a1, 0x18
005aa08c lw $a2, 0x50($sp)
005aa090 jal 0x152400
005aa094 nop 
005aa098 beqz $v0, 0x5aa0ac
005aa09c nop 
005aa0a0 addiu $v0, $zero, 1
005aa0a4 b 0x5aa0c8
005aa0a8 nop 
005aa0ac addiu $s0, $s0, 3
005aa0b0 lb $v0, ($s0)
005aa0b4 dsll32 $v0, $v0, 0x18
005aa0b8 dsra32 $v0, $v0, 0x18
005aa0bc bgez $v0, 0x5aa04c
005aa0c0 nop 
005aa0c4 move $v0, $zero
005aa0c8 ld $ra, 0x10($sp)
005aa0cc xori.b $w0, $w0, 0xb0
005aa0d0 addiu $sp, $sp, 0x60
005aa0d4 jr $ra
005aa0d8 nop 
005aa0dc nop 
005aa0e0 addiu $sp, $sp, -0xa0
005aa0e4 sd $ra, 0x80($sp)
005aa0e8 dps.w.ph $ac0, $sp, $s7
005aa0ec .byte 0x60, 0x00, 0xb6, 0x7f
005aa0f0 subu.qb $zero, $sp, $s5
005aa0f4 ext $s4, $sp, 1, 1
005aa0f8 dpa.w.ph $ac0, $sp, $s3
005aa0fc .byte 0x20, 0x00, 0xb2, 0x7f
005aa100 addu.qb $zero, $sp, $s1
005aa104 ext $s0, $sp, 0, 1
005aa108 lui $v1, 0xb6
005aa10c lhu $v1, 0x7bd2($v1)
005aa110 andi $v1, $v1, 0xffff
005aa114 slti $at, $v1, 0x1200
005aa118 beqz $at, 0x5aa3f4
005aa11c nop 
005aa120 lui $v0, 0xb6
005aa124 lbu $v0, 0x7bd6($v0)
005aa128 andi $s6, $v0, 0xff
005aa12c slti $at, $s6, 0x21
005aa130 bnez $at, 0x5aa13c
005aa134 nop 
005aa138 addiu $s6, $zero, 0x10
005aa13c sll $v1, $s6, 7
005aa140 addiu $v0, $zero, 0x20
005aa144 sra $s6, $v1, 5
005aa148 bgez $v1, 0x5aa158
005aa14c nop 
005aa150 addiu $v0, $v1, 0x1f
005aa154 sra $s6, $v0, 5
005aa158 slti $at, $s6, 0x80
005aa15c bnez $at, 0x5aa168
005aa160 nop 
005aa164 addiu $s6, $zero, 0x7f
005aa168 addiu $s0, $sp, 0x98
005aa16c lui $v0, 0xb6
005aa170 lhu $v0, 0x7bd2($v0)
005aa174 andi $v0, $v0, 0xffff
005aa178 sll $v1, $v0, 3
005aa17c lui $v0, 0x5d
005aa180 addiu $v0, $v0, -0x4d00
005aa184 addu $a1, $v0, $v1
005aa188 move $a0, $s0
005aa18c addiu $a2, $zero, 8
005aa190 jal 0x118a60
005aa194 nop 
005aa198 lw $v1, ($s0)
005aa19c andi $s5, $v1, 0x7f
005aa1a0 lw $v1, ($s0)
005aa1a4 andi $s7, $v1, 0x80
005aa1a8 addiu $v1, $zero, 4
005aa1ac beq $s5, $v1, 0x5aa310
005aa1b0 nop 
005aa1b4 addiu $v1, $zero, 3
005aa1b8 beq $s5, $v1, 0x5aa310
005aa1bc nop 
005aa1c0 addiu $v1, $zero, 2
005aa1c4 beq $s5, $v1, 0x5aa284
005aa1c8 nop 
005aa1cc addiu $v1, $zero, 1
005aa1d0 beq $s5, $v1, 0x5aa1e8
005aa1d4 nop 
005aa1d8 beqz $s5, 0x5aa3f4
005aa1dc nop 
005aa1e0 b 0x5aa360
005aa1e4 nop 
005aa1e8 move $s1, $zero
005aa1ec lbu $v0, 6($s0)
005aa1f0 andi $v0, $v0, 0xff
005aa1f4 andi $v0, $v0, 0x7f
005aa1f8 sll $v1, $v0, 8
005aa1fc lbu $v0, 4($s0)
005aa200 andi $v0, $v0, 0xff
005aa204 or $s2, $v0, $v1
005aa208 lbu $v0, 5($s0)
005aa20c andi $s3, $v0, 0xff
005aa210 move $a0, $s1
005aa214 move $a1, $s3
005aa218 jal 0x155510
005aa21c nop 
005aa220 lui $v0, 0x7000
005aa224 lw $v0, 0x1114($v0)
005aa228 lb $v0, -0x3e00($v0)
005aa22c dsll32 $v1, $v0, 0x18
005aa230 dsra32 $v1, $v1, 0x18
005aa234 addiu $v0, $zero, 5
005aa238 beq $v1, $v0, 0x5aa254
005aa23c nop 
005aa240 lbu $v0, 6($s0)
005aa244 andi $v0, $v0, 0xff
005aa248 andi $v0, $v0, 0x80
005aa24c bnez $v0, 0x5aa26c
005aa250 nop 
005aa254 move $a0, $s1
005aa258 move $a1, $s2
005aa25c jal 0x1552d0
005aa260 nop 
005aa264 b 0x5aa3f4
005aa268 nop 
005aa26c move $a0, $s1
005aa270 move $a1, $s2
005aa274 jal 0x155330
005aa278 nop 
005aa27c b 0x5aa3f4
005aa280 nop 
005aa284 addiu $s1, $zero, 1
005aa288 lbu $v0, 4($s0)
005aa28c andi $s2, $v0, 0xff
005aa290 lbu $v0, 5($s0)
005aa294 andi $v1, $v0, 0xff
005aa298 lui $v0, 0x1a
005aa29c lw $v0, -0x1bc8($v0)
005aa2a0 lb $v0, 8($v0)
005aa2a4 dsll32 $v0, $v0, 0x18
005aa2a8 dsra32 $v0, $v0, 0x18
005aa2ac .byte 0x18, 0x20, 0x62, 0x00
005aa2b0 addiu $v0, $zero, 0xf
005aa2b4 lui $v0, 0x8888
005aa2b8 ori $v0, $v0, 0x8889
005aa2bc mult $v0, $a0
005aa2c0 srl $v1, $a0, 0x1f
005aa2c4 nop 
005aa2c8 mfhi $v0
005aa2cc addu $v0, $v0, $a0
005aa2d0 sra $v0, $v0, 3
005aa2d4 addu $s3, $v0, $v1
005aa2d8 move $a0, $s1
005aa2dc move $a1, $s3
005aa2e0 jal 0x155510
005aa2e4 nop 
005aa2e8 lui $v0, 0x1e
005aa2ec lw $v0, -0x3fc0($v0)
005aa2f0 lw $v0, ($v0)
005aa2f4 move $a0, $s1
005aa2f8 lw $a1, 0x78($v0)
005aa2fc move $a2, $s2
005aa300 jal 0x155300
005aa304 nop 
005aa308 b 0x5aa3f4
005aa30c nop 
005aa310 move $a0, $s0
005aa314 jal 0x5a9fa0
005aa318 nop 
005aa31c addiu $s1, $s5, -3
005aa320 lbu $v0, 4($s0)
005aa324 andi $s2, $v0, 0xff
005aa328 lbu $v0, 5($s0)
005aa32c andi $s3, $v0, 0xff
005aa330 lbu $v0, 6($s0)
005aa334 andi $s4, $v0, 0xff
005aa338 lui $a0, 0xb6
005aa33c addiu $a0, $a0, 0x7bd0
005aa340 move $a1, $s1
005aa344 move $a2, $s2
005aa348 move $a3, $s3
005aa34c move $t0, $s4
005aa350 jal 0x155c60
005aa354 nop 
005aa358 b 0x5aa3f4
005aa35c nop 
005aa360 move $a0, $s0
005aa364 jal 0x5a9fa0
005aa368 nop 
005aa36c addiu $s5, $s5, -5
005aa370 lui $v0, 0x5d
005aa374 addiu $v0, $v0, 0x4300
005aa378 addu $v0, $v0, $s5
005aa37c lbu $v0, ($v0)
005aa380 andi $a0, $v0, 0xff
005aa384 jal 0x5a9fb0
005aa388 nop 
005aa38c move $s4, $v0
005aa390 bltz $v0, 0x5aa3f4
005aa394 nop 
005aa398 addiu $s1, $s4, 2
005aa39c lbu $v0, 4($s0)
005aa3a0 andi $s2, $v0, 0xff
005aa3a4 lbu $v0, 5($s0)
005aa3a8 andi $s3, $v0, 0xff
005aa3ac lbu $v0, 6($s0)
005aa3b0 andi $s4, $v0, 0xff
005aa3b4 move $a0, $s5
005aa3b8 move $a1, $s2
005aa3bc move $a2, $s1
005aa3c0 move $a3, $s4
005aa3c4 jal 0x5aa020
005aa3c8 nop 
005aa3cc bnez $v0, 0x5aa3f4
005aa3d0 nop 
005aa3d4 lui $a0, 0xb6
005aa3d8 addiu $a0, $a0, 0x7bd0
005aa3dc move $a1, $s1
005aa3e0 move $a2, $s2
005aa3e4 move $a3, $s3
005aa3e8 move $t0, $s4
005aa3ec jal 0x155c60
005aa3f0 nop 
005aa3f4 ld $ra, 0x80($sp)
005aa3f8 .byte 0x70, 0x00, 0xb7, 0x7b
005aa3fc ld.b $w1, -0x4a($zero)
005aa400 aver_u.h $w1, $w0, $w21
005aa404 xori.b $w1, $w0, 0xb4
005aa408 .byte 0x30, 0x00, 0xb3, 0x7b
005aa40c ld.b $w0, -0x4e($zero)
005aa410 aver_u.h $w0, $w0, $w17
005aa414 xori.b $w0, $w0, 0xb0
005aa418 addiu $sp, $sp, 0xa0
005aa41c jr $ra
005aa420 nop 
005aa424 nop 
005aa428 nop 
005aa42c nop 
005aa430 addiu $sp, $sp, -0x60
005aa434 sd $ra, 0x40($sp)
005aa438 dpa.w.ph $ac0, $sp, $s3
005aa43c .byte 0x20, 0x00, 0xb2, 0x7f
005aa440 addu.qb $zero, $sp, $s1
005aa444 ext $s0, $sp, 0, 1
005aa448 sw $a0, 0x50($sp)
005aa44c lw $v0, 0x50($sp)
005aa450 sll $v1, $v0, 3
005aa454 lui $v0, 0x5d
005aa458 addiu $v0, $v0, -0x4d00
005aa45c addu $s2, $v0, $v1
005aa460 lw $v0, ($s2)
005aa464 andi $s1, $v0, 0x7f
005aa468 addiu $v0, $zero, 4
005aa46c beq $s1, $v0, 0x5aa4a8
005aa470 nop 
005aa474 addiu $v0, $zero, 3
005aa478 beq $s1, $v0, 0x5aa4a8
005aa47c nop 
005aa480 addiu $v0, $zero, 2
005aa484 beq $s1, $v0, 0x5aa4a8
005aa488 nop 
005aa48c addiu $v0, $zero, 1
005aa490 beq $s1, $v0, 0x5aa4a8
005aa494 nop 
005aa498 beqz $s1, 0x5aa4a8
005aa49c nop 
005aa4a0 b 0x5aa4b4
005aa4a4 nop 
005aa4a8 move $v0, $zero
005aa4ac b 0x5aa598
005aa4b0 nop 
005aa4b4 addiu $s1, $s1, -5
005aa4b8 lbu $v0, 6($s2)
005aa4bc andi $v0, $v0, 0xff
005aa4c0 andi $s0, $v0, 1
005aa4c4 lui $v0, 0x1a
005aa4c8 lw $v0, -0x1bc0($v0)
005aa4cc addu $v0, $v0, $s0
005aa4d0 lb $v0, 0x39($v0)
005aa4d4 dsll32 $v1, $v0, 0x18
005aa4d8 dsra32 $v1, $v1, 0x18
005aa4dc addiu $v0, $zero, -1
005aa4e0 beq $v1, $v0, 0x5aa528
005aa4e4 nop 
005aa4e8 lui $v0, 0x1a
005aa4ec lw $v0, -0x1bc0($v0)
005aa4f0 addu $v0, $v0, $s0
005aa4f4 lb $v0, 0x39($v0)
005aa4f8 dsll32 $v1, $v0, 0x18
005aa4fc dsra32 $v1, $v1, 0x18
005aa500 lui $v0, 0x5d
005aa504 addiu $v0, $v0, 0x4300
005aa508 addu $v0, $v0, $v1
005aa50c lbu $v0, ($v0)
005aa510 andi $v0, $v0, 0xff
005aa514 bne $s1, $v0, 0x5aa528
005aa518 nop 
005aa51c move $v0, $zero
005aa520 b 0x5aa598
005aa524 nop 
005aa528 addiu $a0, $s0, 2
005aa52c jal 0x155d40
005aa530 nop 
005aa534 sll $v0, $s0, 1
005aa538 addu $v0, $v0, $s0
005aa53c sll $v0, $v0, 0x11
005aa540 lui $at, 0x1bc
005aa544 ori $at, $at, 0x8000