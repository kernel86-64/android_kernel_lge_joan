/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * VFE48 Bayer smoke-test configuration, not sensor-specific image tuning.
 * Register facts and fixed-point formats: docs/joan-spectra180-bringup.md.
 */
#ifndef QC_CAMSS_VFE48_ISP_H
#define QC_CAMSS_VFE48_ISP_H

#define VFE48_MODULE_COLOR_EN		0x048
#define VFE48_MODULE_LENS_DEMOSAIC	BIT(10)
#define VFE48_MODULE_COLOR_GAMMA		BIT(3)
#define VFE48_MODULE_COLOR_RGB_TO_YUV	BIT(5)
#define VFE48_IO_FORMAT			0x088
#define VFE48_IO_FORMAT_ENC_BPP		GENMASK(13, 12)

#define VFE48_DEMOSAIC_CFG		0x6f8
#define VFE48_DEMOSAIC_WB			0x6fc
#define VFE48_DEMOSAIC_INTERP		0x71c
#define VFE48_DEMOSAIC_CLASSIFIER		0x720
#define VFE48_GAMMA_BANK_SEL		0x798
#define VFE48_RGB_TO_YUV			0x7f4

#define VFE48_CGC_OVERRIDE_0		0x034
#define VFE48_CGC_GAMMA			BIT(3)
#define VFE48_DMI_CFG			0xc24
#define VFE48_DMI_ADDR			0xc28
#define VFE48_DMI_DATA_LO			0xc30
#define VFE48_DMI_CFG_DEFAULT		0x100
#define VFE48_DMI_GAMMA_G_BANK0		0x1a
#define VFE48_DMI_GAMMA_B_BANK0		0x1c
#define VFE48_DMI_GAMMA_R_BANK0		0x1e
#define VFE48_GAMMA_ENTRIES		512
#define VFE48_GAMMA_BITS			14

static void vfe48_isp_linear_gamma(struct vfe_device *vfe)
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
		for (i = 0; i < VFE48_GAMMA_ENTRIES; i++)
			writel_relaxed((32 << VFE48_GAMMA_BITS) | (i * 32),
				       vfe->base + VFE48_DMI_DATA_LO);
	}

	writel_relaxed(VFE48_DMI_CFG_DEFAULT, vfe->base + VFE48_DMI_CFG);
	writel_relaxed(0, vfe->base + VFE48_DMI_ADDR);
	/* Finish all LUT writes before selecting the newly populated banks. */
	wmb();
	writel_relaxed(0, vfe->base + VFE48_GAMMA_BANK_SEL);
	writel_relaxed(cgc, vfe->base + VFE48_CGC_OVERRIDE_0);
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
	/*
	 * Non-directional startup settings. Explicitly zero the coefficients
	 * and classifier; image reconstruction still needs hardware validation.
	 */
	writel_relaxed(BIT(0) | BIT(1), vfe->base + VFE48_DEMOSAIC_CFG);
	/* Both stripes: Q7 white balance and zero offsets. */
	vfe48_isp_set_wb(vfe, vfe->isp_red, vfe->isp_blue);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 8);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 12);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 24);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_WB + 28);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_INTERP);
	writel_relaxed(0, vfe->base + VFE48_DEMOSAIC_CLASSIFIER);

	vfe48_isp_linear_gamma(vfe);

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
