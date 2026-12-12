# Düşman Görselleri ve VFX Çalışmaları

Bu not, ERASHU projesinde düşman görünümü ve saldırı efektleri için yapılan son oturumdaki çalışmaları özetler.

## Yapılanlar

- Caner klasöründeki yedi düşman için model, yürüme ve mevcut saldırı animasyonu varlıkları belirlendi.
- Caner düşman materyallerinin gri varsayılan materyale düşmesine yol açan eksik Skeletal Mesh kullanım ayarı giderildi. Düşman materyalleri, Skeletal Mesh kullanımına uygun proje içi `M_GLTF_Skeletal` materyal kopyasına bağlandı.
- Arkadan çıkan hareket izi kaldırıldı.
- Aksolotl tükürüğü ve yengeç baloncukları için, arkadaki izden ayrı pembe Niagara saldırı efekti kopyası oluşturuldu.
- İstakoz görselinin içindeki prototip küreyi gizlemek için düşman Blueprint'indeki eski statik meshleri kapatma değişikliği yapıldı.
- Düşmanların yan yürümesini düzeltmek üzere görsel modele uygulanan hatalı 90 derece dönüş kaldırıldı.
- Yürüme ve saldırı animasyonlarını bağlamak için kod değişiklikleri yapıldı: su böceği ısırığı, iki kerevit saldırısı ve balıkçıl sıçraması. Ayrı saldırı klibi bulunmayan modellerde mevcut animasyonun kısa saldırı hareketi olarak kullanılması planlandı.

## Derleme ve doğrulama

- Oyun hedefi son kod değişiklikleriyle başarıyla derlendi.
- Editör hedefi bazı denemelerde açık Unreal Editor işleminin DLL kilidi nedeniyle tamamlanamadı.
- Yedi materyalin yeni ana materyale bağlı olduğu yeniden yüklenerek doğrulandı.
- Düşmanların animasyon ve yön görünümü son kez oyun içinde doğrulanmadı.

## Mevcut branch notu

Bu belge oluşturulurken çalışma ağacı temizdi ve `main`, `origin/main` ile aynı `cc66441` commit'indeydi. Önceki oturumda üzerinde çalışılan tüm kod ve VFX değişiklikleri bu checkout'ta görünmediğinden bu commit yalnızca yapılanları belgelemektedir. Kodun ve yeni VFX varlıklarının da repoda bulunması gerekiyorsa ayrıca yeniden uygulanıp doğrulanmaları gerekir.
