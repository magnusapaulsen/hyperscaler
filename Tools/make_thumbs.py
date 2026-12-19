# Builds the shop product photos in Data/Thumbs from the Blender preview renders.
import os
from PIL import Image
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = os.path.join(root, 'Art', 'previews', 'after')
dst = os.path.join(root, 'Data', 'Thumbs')
os.makedirs(dst, exist_ok=True)
m = {
    'case_mini': 'SM_CASE_T0', 'case_mid': 'SM_CASE_T1', 'case_frame8': 'SM_FRAME_8',
    'mb_a320': 'SM_MB_MATX', 'mb_b450': 'SM_MB_ATX', 'mb_mining': 'SM_MB_MINING', 'mb_server': 'SM_MB_SERVER',
    'cpu_ath3000': 'SM_CPU_AMD', 'cpu_r5_3600': 'SM_CPU_AMD', 'cpu_r5_5600': 'SM_CPU_AMD', 'cpu_r7_5700x': 'SM_CPU_AMD',
    'cpu_r9_5950x': 'SM_CPU_AMD', 'cpu_epyc': 'SM_CPU_EPYC',
    'cool_stock': 'SM_COOL_STOCK', 'cool_212': 'SM_COOL_TOWER', 'cool_aio360': 'SM_COOL_AIO',
    'ram_ddr4_8': 'SM_RAM', 'ram_ddr4_16': 'SM_RAM', 'ram_ddr4_32': 'SM_RAM', 'ram_ddr4_64': 'SM_RAM',
    'ram_ddr5_32': 'SM_RAM_SRV', 'ram_ddr5_64': 'SM_RAM_SRV',
    'sto_2': 'SM_NVME', 'sto_1': 'SM_HDD', 'sto_4': 'SM_NVME', 'sto_6': 'SM_SSD_SRV', 'psu_srv': 'SM_PSU_SRV',
    'psu_450': 'SM_PSU', 'psu_750': 'SM_PSU', 'psu_1600': 'SM_PSU',
    **{l.split(',')[0]: 'SM_GPU_' + l.split(',')[0] for l in open(os.path.join(root, 'Data', 'Parts.csv'), encoding='utf-8') if ',GPU,' in l},
}
m['power_strip'] = 'SM_P_PowerStripShop'
for pid, mesh in m.items():
    im = Image.open(os.path.join(src, mesh + '.png')).convert('RGB')
    w, h = im.size
    th = int(w * 152 / 212)
    if th <= h:
        im = im.crop((0, (h - th) // 2, w, (h + th) // 2))
    else:
        tw = int(h * 212 / 152)
        im = im.crop(((w - tw) // 2, 0, (w + tw) // 2, h))
    im.resize((424, 304), Image.LANCZOS).save(os.path.join(dst, pid + '.png'))
print(len(m), 'thumbnails')
