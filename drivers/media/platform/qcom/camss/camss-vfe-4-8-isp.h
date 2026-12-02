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
 * offset 0x7920). Optical black level (RAW10 64 -> 14-bit 1024) is subtracted
 * upstream in DEMUX48 before DEMOSAIC/WB/CCM.
 */
static const u16 vfe48_imx351_gamma_lut[VFE48_GAMMA_ENTRIES] = {
	    0,   133,   266,   399,   533,   666,   798,   931,
	 1064,  1196,  1329,  1461,  1593,  1725,  1856,  1987,
	 2118,  2249,  2379,  2509,  2638,  2767,  2896,  3024,
	 3151,  3278,  3405,  3530,  3656,  3780,  3904,  4027,
	 4149,  4271,  4391,  4510,  4627,  4744,  4858,  4971,
	 5082,  5191,  5297,  5402,  5504,  5604,  5701,  5796,
	 5889,  5979,  6068,  6155,  6240,  6324,  6406,  6487,
	 6566,  6644,  6721,  6798,  6873,  6947,  7021,  7095,
	 7168,  7241,  7313,  7385,  7457,  7528,  7598,  7668,
	 7737,  7805,  7872,  7939,  8004,  8069,  8133,  8195,
	 8256,  8316,  8375,  8432,  8488,  8544,  8598,  8651,
	 8703,  8754,  8804,  8853,  8901,  8949,  8995,  9041,
	 9086,  9130,  9174,  9216,  9259,  9300,  9341,  9382,
	 9422,  9462,  9501,  9539,  9578,  9616,  9653,  9691,
	 9728,  9765,  9802,  9838,  9875,  9911,  9947,  9982,
	10018, 10053, 10088, 10123, 10158, 10192, 10227, 10261,
	10295, 10328, 10362, 10395, 10428, 10461, 10494, 10526,
	10559, 10591, 10623, 10654, 10686, 10717, 10748, 10779,
	10810, 10840, 10871, 10901, 10931, 10961, 10990, 11020,
	11049, 11078, 11106, 11135, 11163, 11192, 11220, 11248,
	11275, 11303, 11330, 11357, 11384, 11411, 11437, 11464,
	11490, 11516, 11542, 11567, 11593, 11618, 11643, 11668,
	11693, 11717, 11741, 11766, 11790, 11813, 11837, 11861,
	11884, 11907, 11930, 11953, 11975, 11998, 12020, 12042,
	12064, 12085, 12107, 12128, 12150, 12171, 12191, 12212,
	12233, 12253, 12273, 12293, 12313, 12333, 12352, 12371,
	12390, 12409, 12428, 12447, 12465, 12484, 12502, 12520,
	12538, 12556, 12573, 12591, 12608, 12625, 12642, 12659,
	12676, 12693, 12709, 12726, 12742, 12758, 12774, 12790,
	12806, 12821, 12837, 12852, 12868, 12883, 12898, 12913,
	12928, 12942, 12957, 12972, 12986, 13001, 13015, 13029,
	13043, 13057, 13071, 13085, 13099, 13113, 13126, 13140,
	13153, 13167, 13180, 13194, 13207, 13220, 13233, 13246,
	13259, 13272, 13285, 13298, 13310, 13323, 13336, 13349,
	13361, 13374, 13386, 13399, 13411, 13424, 13436, 13448,
	13461, 13473, 13485, 13498, 13510, 13522, 13534, 13547,
	13559, 13571, 13583, 13595, 13608, 13620, 13632, 13644,
	13656, 13669, 13681, 13693, 13705, 13717, 13730, 13742,
	13754, 13766, 13779, 13791, 13803, 13815, 13828, 13840,
	13852, 13864, 13877, 13889, 13901, 13913, 13926, 13938,
	13950, 13962, 13975, 13987, 13999, 14012, 14024, 14036,
	14048, 14061, 14073, 14085, 14098, 14110, 14122, 14135,
	14147, 14159, 14172, 14184, 14196, 14209, 14221, 14233,
	14246, 14258, 14270, 14283, 14295, 14307, 14320, 14332,
	14345, 14357, 14369, 14382, 14394, 14406, 14419, 14431,
	14444, 14456, 14468, 14481, 14493, 14506, 14518, 14530,
	14543, 14555, 14568, 14580, 14592, 14605, 14617, 14630,
	14642, 14655, 14667, 14679, 14692, 14704, 14717, 14729,
	14742, 14754, 14766, 14779, 14791, 14804, 14816, 14829,
	14841, 14854, 14866, 14879, 14891, 14903, 14916, 14928,
	14941, 14953, 14966, 14978, 14991, 15003, 15016, 15028,
	15041, 15053, 15066, 15078, 15091, 15103, 15116, 15128,
	15141, 15153, 15166, 15178, 15191, 15203, 15216, 15228,
	15241, 15253, 15266, 15278, 15291, 15303, 15316, 15328,
	15341, 15353, 15366, 15378, 15391, 15403, 15416, 15428,
	15441, 15454, 15466, 15479, 15491, 15504, 15516, 15529,
	15541, 15554, 15566, 15579, 15591, 15604, 15617, 15629,
	15642, 15654, 15667, 15679, 15692, 15704, 15717, 15729,
	15742, 15755, 15767, 15780, 15792, 15805, 15817, 15830,
	15842, 15855, 15868, 15880, 15893, 15905, 15918, 15930,
	15943, 15956, 15968, 15981, 15993, 16006, 16018, 16031,
	16043, 16056, 16069, 16081, 16094, 16106, 16119, 16131,
	16144, 16157, 16169, 16182, 16194, 16207, 16219, 16232,
	16245, 16257, 16270, 16282, 16295, 16307, 16320, 16333,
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
