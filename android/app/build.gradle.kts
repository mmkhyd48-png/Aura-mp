plugins {
    id("com.android.application")
    id("dev.flutter.flutter-gradle-plugin")
}

val releaseKeystore = providers.environmentVariable("AURA_KEYSTORE_PATH").orNull

android {
    namespace = "com.auramp.launcher"
    compileSdk = flutter.compileSdkVersion
    ndkVersion = flutter.ndkVersion

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    defaultConfig {
        applicationId = "com.auramp.launcher"
        minSdk = flutter.minSdkVersion
        targetSdk = flutter.targetSdkVersion
        versionCode = flutter.versionCode
        versionName = flutter.versionName
    }

    sourceSets.getByName("main").java.srcDir("../../native/platform/android/java")

    externalNativeBuild {
        cmake {
            path = file("../../native/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    signingConfigs {
        if (releaseKeystore != null) {
            create("distribution") {
                storeFile = file(releaseKeystore)
                storePassword = providers.environmentVariable("AURA_KEYSTORE_PASSWORD").get()
                keyAlias = providers.environmentVariable("AURA_KEY_ALIAS").get()
                keyPassword = providers.environmentVariable("AURA_KEY_PASSWORD").get()
            }
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.getByName(
                if (releaseKeystore == null) "debug" else "distribution"
            )
        }
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

flutter {
    source = "../.."
}

androidComponents {
    onVariants(selector().withBuildType("debug")) { variant ->
        // Aura's gameplay renderer uses GLES. Omit Flutter's optional Vulkan validation layer.
        variant.packaging.jniLibs.excludes.add("**/libVkLayer_khronos_validation.so")
    }
}
