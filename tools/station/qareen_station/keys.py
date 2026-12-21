"""The station's key: ECDSA P-256 over SHA-256, the same scheme and key id the
device already verifies scope tokens and manifests with (hb_crypto.c key id 1).

The private key is written as PKCS#8 encrypted with a passphrase, at a path the
operator names. There is no default path and nothing here looks beside the code
for a key: a key next to the code is the failure this whole design exists to
avoid.
"""
import hashlib
import os

from cryptography.exceptions import InvalidSignature
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

ALG = "ECDSA-P256-SHA256"


def generate(private_path, public_path, passphrase: bytes):
    key = ec.generate_private_key(ec.SECP256R1())
    with open(private_path, "wb") as f:
        f.write(key.private_bytes(serialization.Encoding.PEM,
                                 serialization.PrivateFormat.PKCS8,
                                 serialization.BestAvailableEncryption(passphrase)))
    os.chmod(private_path, 0o600)
    with open(public_path, "wb") as f:
        f.write(public_bytes(key.public_key()))
    return fingerprint(key.public_key())


def public_bytes(pub) -> bytes:
    return pub.public_bytes(serialization.Encoding.PEM,
                            serialization.PublicFormat.SubjectPublicKeyInfo)


def public_der(pub) -> bytes:
    return pub.public_bytes(serialization.Encoding.DER,
                            serialization.PublicFormat.SubjectPublicKeyInfo)


def fingerprint(pub) -> str:
    der = pub.public_bytes(serialization.Encoding.DER,
                           serialization.PublicFormat.SubjectPublicKeyInfo)
    return hashlib.sha256(der).hexdigest()


def sign_rsa_pss(key, data: bytes) -> bytes:
    from cryptography.hazmat.primitives.asymmetric import padding
    return key.sign(data, padding.PSS(mgf=padding.MGF1(hashes.SHA256()),
                                      salt_length=hashes.SHA256().digest_size),
                    hashes.SHA256())


def verify_rsa_pss(pub, data: bytes, sig: bytes) -> bool:
    from cryptography.hazmat.primitives.asymmetric import padding
    try:
        pub.verify(sig, data, padding.PSS(mgf=padding.MGF1(hashes.SHA256()),
                                          salt_length=padding.PSS.AUTO),
                   hashes.SHA256())
        return True
    except Exception:
        return False


def load_private(path, passphrase: bytes):
    with open(path, "rb") as f:
        return serialization.load_pem_private_key(f.read(), password=passphrase)


def load_der_public(der):
    return serialization.load_der_public_key(der)


def load_public(path):
    with open(path, "rb") as f:
        return serialization.load_pem_public_key(f.read())


def sign(key, data: bytes) -> bytes:
    return key.sign(data, ec.ECDSA(hashes.SHA256()))


def verify(pub, data: bytes, sig: bytes) -> bool:
    try:
        pub.verify(sig, data, ec.ECDSA(hashes.SHA256()))
        return True
    except InvalidSignature:
        return False
