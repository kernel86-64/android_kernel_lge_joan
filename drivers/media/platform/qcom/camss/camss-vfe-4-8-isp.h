/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * VFE48 Bayer ISP configuration for LG V30 (IMX351).
 * Register facts and calibration provenance: docs/joan-spectra180-bringup.md.
 */
#ifndef QC_CAMSS_VFE48_ISP_H
#define QC_CAMSS_VFE48_ISP_H

#define VFE48_MODULE_COLOR_EN		0x048
#define VFE48_MODULE_LENS_DEMOSAIC	BIT(10)
#define VFE48_MODULE_COLOR_CCM		BIT(1)
#define VFE48_MODULE_COLOR_GAMMA	BIT(3)
#define VFE48_MODULE_COLOR_RGB_TO_YUV	BIT(5)
#define VFE48_IO_FORMAT			0x088
#define VFE48_IO_FORMAT_ENC_BPP		GENMASK(13, 12)

#define VFE48_DEMOSAIC_CFG		0x6f8
#define VFE48_DEMOSAIC_DIR_G_DIS	BIT(0)
#define VFE48_DEMOSAIC_DIR_RB_DIS	BIT(1)
#define VFE48_DEMOSAIC_DYN_G_CLAMP	BIT(8)
#define VFE48_DEMOSAIC_DYN_RB_CLAMP	BIT(9)
#define VFE48_DEMOSAIC_WB		0x6fc
#define VFE48_DEMOSAIC_INTERP		0x71c
#define VFE48_DEMOSAIC_CLASSIFIER	0x720
#define VFE48_COLOR_CORRECT		0x760
#define VFE48_GAMMA_BANK_SEL		0x798
#define VFE48_RGB_TO_YUV		0x7f4

#define VFE48_CGC_OVERRIDE_0		0x034
#define VFE48_CGC_GAMMA			BIT(3)
#define VFE48_DMI_CFG			0xc24
#define VFE48_DMI_ADDR			0xc28
#define VFE48_DMI_DATA_LO		0xc30
#define VFE48_DMI_CFG_DEFAULT		0x100
#define VFE48_DMI_GAMMA_G_BANK0		0x1a
#define VFE48_DMI_GAMMA_B_BANK0		0x1c
#define VFE48_DMI_GAMMA_R_BANK0		0x1e
#define VFE48_GAMMA_ENTRIES		512
#define VFE48_GAMMA_BITS		14
#define VFE48_GAMMA_MAX			16384

/*
 * LG US998 30b IMX351 default 14-bit gamma curve (libchromatix_imx351_preview
 * offset 0x7920), shifted for IMX351 RAW10 optical black level (64/1024 ->
 * LUT index 32) so shadows map to true black without a separate pedestal block.
 */
static const u16 vfe48_imx351_gamma_lut[VFE48_GAMMA_ENTRIES] = {
	    0,     0,     0,     0,     0,     0,     0,     0,
	    0,     0,     0,     0,     0,     0,     0,     0,
	    0,     0,     0,     0,     0,     0,     0,     0,
	    0,     0,     0,     0,     0,     0,     0,     0,
	    0,   142,   284,   426,   569,   710,   851,   993,
	 1135,  1276,  1417,  1558,  1699,  1839,  1979,  2118,
	 2258,  2397,  2535,  2673,  2810,  2948,  3084,  3219,
	 3355,  3489,  3623,  3756,  3888,  4019,  4150,  4280,
	 4407,  4534,  4659,  4783,  4904,  5023,  5141,  5255,
	 5368,  5477,  5585,  5689,  5790,  5890,  5986,  6080,
	 6173,  6263,  6352,  6439,  6524,  6608,  6691,  6773,
	 6854,  6933,  7012,  7091,  7169,  7246,  7323,  7400,
	 7477,  7552,  7627,  7701,  7774,  7846,  7917,  7987,
	 8057,  8125,  8192,  8257,  8321,  8383,  8444,  8504,
	 8563,  8620,  8676,  8731,  8785,  8837,  8889,  8940,
	 8989,  9039,  9087,  9133,  9180,  9225,  9270,  9314,
	 9358,  9401,  9444,  9486,  9527,  9568,  9609,  9649,
	 9689,  9729,  9768,  9807,  9846,  9885,  9924,  9962,
	 9999, 10037, 10075, 10112, 10149, 10186, 10223, 10259,
	10296, 10331, 10367, 10402, 10437, 10473, 10507, 10542,
	10577, 10611, 10644, 10678, 10711, 10744, 10778, 10811,
	10843, 10876, 10908, 10940, 10971, 11003, 11034, 11065,
	11095, 11126, 11156, 11187, 11217, 11247, 11276, 11305,
	11334, 11363, 11392, 11420, 11448, 11477, 11504, 11532,
	11559, 11587, 11614, 11640, 11667, 11694, 11719, 11745,
	11771, 11797, 11822, 11847, 11872, 11897, 11921, 11946,
	11970, 11994, 12018, 12041, 12065, 12087, 12110, 12133,
	12156, 12178, 12200, 12222, 12244, 12266, 12287, 12308,
	12330, 12350, 12370, 12391, 12411, 12431, 12451, 12471,
	12491, 12510, 12529, 12548, 12567, 12586, 12604, 12622,
	12640, 12658, 12676, 12695, 12712, 12730, 12747, 12764,
	12781, 12798, 12814, 12831, 12847, 12864, 12880, 12896,
	12912, 12928, 12943, 12959, 12975, 12990, 13006, 13021,
	13036, 13051, 13066, 13081, 13096, 13111, 13125, 13140,
	13153, 13168, 13182, 13197, 13211, 13225, 13239, 13253,
	13266, 13280, 13294, 13307, 13321, 13335, 13349, 13361,
	13375, 13388, 13402, 13415, 13428, 13441, 13455, 13468,
	13481, 13494, 13507, 13520, 13533, 13547, 13559, 13572,
	13585, 13598, 13612, 13624, 13637, 13650, 13663, 13677,
	13689, 13702, 13715, 13729, 13742, 13754, 13767, 13781,
	13794, 13807, 13820, 13833, 13846, 13859, 13872, 13885,
	13898, 13911, 13925, 13938, 13951, 13963, 13977, 13990,
	14003, 14017, 14029, 14042, 14055, 14069, 14082, 14095,
	14108, 14121, 14135, 14148, 14160, 14174, 14187, 14200,
	14214, 14226, 14240, 14253, 14266, 14279, 14292, 14305,
	14319, 14332, 14346, 14358, 14371, 14385, 14398, 14411,
	14424, 14438, 14451, 14464, 14477, 14490, 14504, 14517,
	14530, 14544, 14556, 14570, 14583, 14596, 14610, 14623,
	14636, 14650, 14663, 14676, 14689, 14702, 14716, 14729,
	14743, 14755, 14768, 14782, 14795, 14809, 14822, 14835,
	14849, 14862, 14875, 14888, 14901, 14915, 14928, 14942,
	14955, 14968, 14981, 14995, 15008, 15021, 15035, 15048,
	15061, 15075, 15088, 15101, 15115, 15128, 15142, 15155,
	15168, 15181, 15195, 15208, 15221, 15235, 15248, 15262,
	15275, 15288, 15301, 15315, 15328, 15342, 15355, 15368,
	15381, 15395, 15408, 15421, 15435, 15449, 15462, 15475,
	15488, 15502, 15515, 15529, 15542, 15556, 15568, 15582,
	15595, 15609, 15623, 15636, 15649, 15663, 15676, 15689,
	15702, 15716, 15729, 15743, 15757, 15770, 15783, 15796,
	15810, 15823, 15836, 15850, 15864, 15877, 15890, 15903,
	15917, 15930, 15944, 15958, 15971, 15984, 15997, 16011,
	16024, 16037, 16051, 16065, 16078, 16091, 16104, 16118,
	16131, 16145, 16159, 16172, 16185, 16198, 16212, 16225,
	16239, 16252, 16266, 16279, 16292, 16305, 16319, 16333,
};

static void vfe48_isp_write_gamma(struct vfe_device *vfe, bool srgb)
{
	static const u32 banks[] = {
		VFE48_DMI_GAMMA_G_BANK0,
		VFE48_DMI_GAMMA_B_BANK0,
		VFE48_DMI_GAMMA_R_BANK0,
	};
	u32 cgc = readl_relaxed(vfe->base + VFE48_CGC_OVERRIDE_0);
	unsigned int bank, i;

	writel_relaxed(cgc | VFE48_CGC_GAMMA,
		       vfe->base + VFE48_CGC_OVERRIDE_0);
	/* Enable the LUT clock before accessing DMI RAM. */
	wmb();

	for (bank = 0; bank < ARRAY_SIZE(banks); bank++) {
		writel_relaxed(VFE48_DMI_CFG_DEFAULT | banks[bank],
			       vfe->base + VFE48_DMI_CFG);
		writel_relaxed(0, vfe->base + VFE48_DMI_ADDR);
		/* Each word packs a 14-bit base plus the next-point delta. */
		for (i = 0; i < VFE48_GAMMA_ENTRIES; i++) {
			u32 base, next, delta;

			if (srgb) {
				base = vfe48_imx351_gamma_lut[i];
				next = (i + 1 < VFE48_GAMMA_ENTRIES) ?
				       vfe48_imx351_gamma_lut[i + 1] :
				       VFE48_GAMMA_MAX;
				delta = next - base;
			} else {
				base = i * 32;
				delta = 32;
			}
			writel_relaxed(((delta & 0x3fff) << VFE48_GAMMA_BITS) |
				       (base & 0x3fff),
				       vfe->base + VFE48_DMI_DATA_LO);
		}
	}

	writel_relaxed(VFE48_DMI_CFG_DEFAULT, vfe->base + VFE48_DMI_CFG);
	writel_relaxed(0, vfe->base + VFE48_DMI_ADDR);
	/* Finish all LUT writes before selecting the newly populated banks. */
	wmb();
	writel_relaxed(0, vfe->base + VFE48_GAMMA_BANK_SEL);
	writel_relaxed(cgc, vfe->base + VFE48_CGC_OVERRIDE_0);
}

static u32 vfe48_ccm_pair(s16 val)
{
	u32 masked = (u32)val & 0xfff;

	return masked | (masked << 16);
}

static void vfe48_isp_setup_ccm(struct vfe_device *vfe)
{
	/*
	 * LG US998 30b IMX351 D65/D50/outdoor color correction matrix
	 * (libchromatix_imx351_preview offset 0x77e8), Q7 (coefQFactor=0,
	 * unity=128, matching stock chromatix), row-normalized to preserve
	 * neutral gray for AWB.
	 * VFE48 color_correct46 channel order is (G, B, R):
	 *   C0..C2 = GtoG, BtoG, RtoG
	 *   C3..C5 = GtoB, BtoB, RtoB
	 *   C6..C8 = GtoR, BtoR, RtoR
	 */
	static const s16 ccm_q7[9] = {
		 169,  -20,  -21,
		-115,  245,   -2,
		 -96,    4,  220,
	};
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(ccm_q7); i++)
		writel_relaxed(vfe48_ccm_pair(ccm_q7[i]),
			       vfe->base + VFE48_COLOR_CORRECT + i * 4);
	/* Zero K0..K2 offsets for both stripes. */
	writel_relaxed(0, vfe->base + VFE48_COLOR_CORRECT + 36);
	writel_relaxed(0, vfe->base + VFE48_COLOR_CORRECT + 40);
	writel_relaxed(0, vfe->base + VFE48_COLOR_CORRECT + 44);
	/* Q7 (coefQFactor = 0) for left and right stripes. */
	writel_relaxed(0, vfe->base + VFE48_COLOR_CORRECT + 48);
}

static void vfe48_isp_set_wb(struct vfe_device *vfe, u16 red, u16 blue)
{
	/* Left and right stripe: [G, B], then R; each gain is Q7. */
	writel_relaxed(128 | ((u32)blue << 16), vfe->base + VFE48_DEMOSAIC_WB);
	writel_relaxed(red, vfe->base + VFE48_DEMOSAIC_WB + 4);
	writel_relaxed(128 | ((u32)blue << 16), vfe->base + VFE48_DEMOSAIC_WB + 16);
	writel_relaxed(red, vfe->base + VFE48_DEMOSAIC_WB + 20);
	/* Complete both stripe gains before the caller triggers REG_UPDATE. */
	wmb();
}

static void vfe48_isp_setup(struct vfe_device *vfe)
{
	if (vfe->isp_color) {
		/*
		 * Enable directional G/RB demosaic with dynamic clamping to
		 * preserve fine edges and suppress zipper/color moire.
		 */
		writel_relaxed(VFE48_DEMOSAIC_DYN_G_CLAMP |
			       VFE48_DEMOSAIC_DYN_RB_CLAMP,
			       vfe->base + VFE48_DEMOSAIC_CFG);
		writel_relaxed((128 << 8) | (128 << 24),
			       vfe->base + VFE48_DEMOSAIC_INTERP);
		writel_relaxed(256 | (128 << 20),
			       vfe->base + VFE48_DEMOSAIC_CLASSIFIER);
	} else {
		writel_relaxed(VFE48_DEMOSAIC_DIR_G_DIS |
			       VFE48_DEMOSAIC_DIR_RB_DIS,
			       vfe->base + VFE48_DEMOSAIC_CFG);
		writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_INTERP);
		writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_CLASSIFIER);
	}

	/* Both stripes: Q7 white balance and zero offsets. */
	vfe48_isp_set_wb(vfe, vfe->isp_red, vfe->isp_blue);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 8);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 12);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 24);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 28);

	if (vfe->isp_color)
		vfe48_isp_setup_ccm(vfe);

	vfe48_isp_write_gamma(vfe, vfe->isp_color);

	/*
	 * Full-range BT.601 luma, Q8 coefficients summing to 256. The
	 * optional color coefficients come from LG's IMX351 preview CV
	 * block at file offset 0xa3c8; see the provenance document.
	 * Mode 1 keeps neutral chroma to isolate transport/luma faults.
	 */
	writel_relaxed(77, vfe->base + VFE48_RGB_TO_YUV);
	writel_relaxed(150, vfe->base + VFE48_RGB_TO_YUV + 4);
	writel_relaxed(29, vfe->base + VFE48_RGB_TO_YUV + 8);
	writel_relaxed(0, vfe->base + VFE48_RGB_TO_YUV + 12);
	writel_relaxed(vfe->isp_color ? 0x00780078 : 0,
		       vfe->base + VFE48_RGB_TO_YUV + 16);
	writel_relaxed(vfe->isp_color ? 0x0f9f0fa4 : 0,
		       vfe->base + VFE48_RGB_TO_YUV + 20);
	writel_relaxed(vfe->isp_color ? 0x00800080 : 0,
		       vfe->base + VFE48_RGB_TO_YUV + 24);
	writel_relaxed(vfe->isp_color ? 0x0fc50fcc : 0,
		       vfe->base + VFE48_RGB_TO_YUV + 28);
	writel_relaxed(128 | (128 << 16), vfe->base + VFE48_RGB_TO_YUV + 32);

	/* Encoder output is 8-bit; do not alter raw/RDI packing fields. */
	vfe_reg_clr(vfe, VFE48_IO_FORMAT, VFE48_IO_FORMAT_ENC_BPP);
	/* Commit processing configuration before module enables/CAMIF start. */
	wmb();
}

#endif /* QC_CAMSS_VFE48_ISP_H */
