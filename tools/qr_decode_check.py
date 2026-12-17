# Decodes the device's own QR output with OpenCV: python3 tools/qr_decode_check.py ./qrt PAYLOAD...
# Exits non-zero if any payload does not round-trip.
import sys,subprocess,numpy as np,cv2
for payload in sys.argv[2:]:
    bits=subprocess.run([sys.argv[1],payload],capture_output=True,text=True).stdout.strip()
    assert len(bits)==29*29,len(bits)
    m=np.array([int(c) for c in bits],dtype=np.uint8).reshape(29,29)
    img=np.where(m==1,0,255).astype(np.uint8)
    img=np.pad(img,4,constant_values=255)
    img=cv2.resize(img,None,fx=8,fy=8,interpolation=cv2.INTER_NEAREST)
    out,_,_=cv2.QRCodeDetector().detectAndDecode(img)
    print('OK ' if out==payload else 'FAIL',repr(payload),'->',repr(out))
    if out!=payload:sys.exit(1)
