using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Security.Cryptography.Xml;
using System.Xml;
class PackageVerify {
 static byte[] Canon(XmlElement e){var t=new XmlDsigExcC14NTransform();t.LoadInput(e.SelectNodes(". | .//@* | .//node()"));using var o=(Stream)t.GetOutput(typeof(Stream));using var m=new MemoryStream();o.CopyTo(m);return m.ToArray();}
 static byte[] CanonProperty(XmlElement e){
 // This signer emits no xml:base/xml:id or namespace undeclarations, so the
 // C14N 1.1 property transform has the same output as inclusive C14N 1.0.
 var d=new XmlDocument{PreserveWhitespace=true};d.LoadXml(e.OuterXml);
 if(d.SelectNodes("//@*[namespace-uri()='http://www.w3.org/XML/1998/namespace' and (local-name()='base' or local-name()='id')]").Count!=0)throw new Exception("C14N11 special attributes unsupported");
 var t=new XmlDsigC14NTransform();t.LoadInput(d);using var o=(Stream)t.GetOutput(typeof(Stream));using var m=new MemoryStream();o.CopyTo(m);return m.ToArray();
 }
 static byte[] Hash(string alg,byte[] bytes)=>alg.EndsWith("sha512")?SHA512.HashData(bytes):alg.EndsWith("sha256")?SHA256.HashData(bytes):throw new Exception("Unapproved digest");
 static byte[] Data(ZipArchive z,string path){using var s=z.GetEntry(path).Open();using var m=new MemoryStream();s.CopyTo(m);return m.ToArray();}
 static int Main(string[] args){using var z=ZipFile.OpenRead(args[0]);int refs=0;
  foreach(var name in new[]{"author-signature.xml","signature1.xml"}){
   var d=new XmlDocument{PreserveWhitespace=true};d.LoadXml(System.Text.Encoding.UTF8.GetString(Data(z,name)));
   var n=new XmlNamespaceManager(d.NameTable);n.AddNamespace("d",SignedXml.XmlDsigNamespaceUrl);
   foreach(XmlElement r in d.SelectNodes("//d:SignedInfo/d:Reference",n)){
    var uri=r.GetAttribute("URI");byte[] bytes;
    if(uri.StartsWith("#")){var id=uri.Substring(1);var target=(XmlElement)d.SelectSingleNode("//*[@Id='"+id+"']");if(target==null)throw new Exception("Missing property");bytes=CanonProperty(target);}
    else bytes=Data(z,Uri.UnescapeDataString(uri));
    var digest=Hash(((XmlElement)r.SelectSingleNode("d:DigestMethod",n)).GetAttribute("Algorithm"),bytes);
    if(!digest.SequenceEqual(Convert.FromBase64String(r.SelectSingleNode("d:DigestValue",n).InnerText)))throw new Exception("Digest mismatch: "+uri);refs++;
   }
   using var cert=new X509Certificate2(Convert.FromBase64String(d.SelectSingleNode("//d:X509Certificate",n).InnerText));
   using var rsa=cert.GetRSAPublicKey();var si=(XmlElement)d.SelectSingleNode("//d:SignedInfo",n);
   if(!rsa.VerifyData(Canon(si),Convert.FromBase64String(d.SelectSingleNode("//d:SignatureValue",n).InnerText),HashAlgorithmName.SHA512,RSASignaturePadding.Pkcs1))throw new Exception("Invalid signature");
   var now=DateTime.UtcNow;if(now<cert.NotBefore.ToUniversalTime()||now>cert.NotAfter.ToUniversalTime())throw new Exception("Certificate expired/not yet valid");
   Console.WriteLine("PASS: "+name+" RSA-SHA512 signature and references; certificate valid through "+cert.NotAfter.ToUniversalTime().ToString("yyyy-MM-dd"));
  }
  Console.WriteLine("PASS: "+refs+" signed package references verified; offline only, no device acceptance claim");return 0;
 }
}
