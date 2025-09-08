#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <iomanip>
#include <cmath>

#include "../src/job.h"
#include "../src/threadpool.h"

using Clock = std::chrono::high_resolution_clock;
using Duration = std::chrono::duration<double, std::milli>;

// ---------------- CPU-BOUND WORKLOADS ----------------

// Naive O(n^3) matrix multiply
void matrixMultiply(int N) {
    std::vector<std::vector<double>> A(N, std::vector<double>(N, 1.0));
    std::vector<std::vector<double>> B(N, std::vector<double>(N, 2.0));
    std::vector<std::vector<double>> C(N, std::vector<double>(N, 0.0));

    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            for (int k = 0; k < N; k++) {
                C[i][j] += A[i][k] * B[k][j];
            }
        }
    }
}

// Simple Sieve of Eratosthenes
void primeSieve(int N) {
    std::vector<bool> prime(N + 1, true);
    prime[0] = prime[1] = false;
    for (int p = 2; p * p <= N; p++) {
        if (prime[p]) {
            for (int i = p * p; i <= N; i += p)
                prime[i] = false;
        }
    }
}

// Fibonacci calculation (iterative)
long long fibonacci(int n) {
    if (n <= 1) return n;
    long long a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        long long temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

// CPU-intensive mathematical computation
void mandelbrotSet(int iterations) {
    const int width = 100;
    const int height = 100;
    const double xmin = -2.0, xmax = 1.0;
    const double ymin = -1.5, ymax = 1.5;
    
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            double zx = 0.0, zy = 0.0;
            double cx = xmin + (xmax - xmin) * x / width;
            double cy = ymin + (ymax - ymin) * y / height;
            
            int i = 0;
            while (zx * zx + zy * zy < 4.0 && i < iterations) {
                double tmp = zx * zx - zy * zy + cx;
                zy = 2.0 * zx * zy + cy;
                zx = tmp;
                i++;
            }
        }
    }
}

// ---------------- BENCHMARK HELPERS ----------------

template<typename Func>
double benchmarkSingle(Func f, int iterations = 1) {
    auto start = Clock::now();
    for (int i = 0; i < iterations; i++) {
        f();
    }
    auto end = Clock::now();
    return Duration(end - start).count();
}

template<typename Func>
double benchmarkMulti(ThreadPool& pool, Func f, int jobs, int iterations = 1) {
    auto start = Clock::now();

    for (int it = 0; it < iterations; it++) {
        // Submit all jobs
        for (int j = 0; j < jobs; j++) {
            pool.submit(j, f, Priority::MEDIUM);
        }
        
        // Wait for completion
        while (!pool.empty()) {
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    auto end = Clock::now();
    return Duration(end - start).count();
}

void printResults(const std::string& testName, double singleTime, double multiTime, int jobs, int threads) {
    double perJobTime = multiTime / jobs;
    double speedup = singleTime / perJobTime;
    double efficiency = (speedup / threads) * 100.0;
    
    std::cout << "\n[" << testName << "]\n";
    std::cout << "Single-thread: " << std::fixed << std::setprecision(2) << singleTime << " ms\n";
    std::cout << threads << "-thread Scheduler: " << multiTime << " ms\n";
    std::cout << "Per-job average: " << perJobTime << " ms\n";
    std::cout << "Speedup: " << std::fixed << std::setprecision(2) << speedup << "x\n";
    std::cout << "Efficiency: " << std::fixed << std::setprecision(1) << efficiency << "%\n";
    
    if (speedup > 1.0) {
        std::cout << "Performance improvement achieved\n";
    } else {
        std::cout << "No performance improvement (overhead too high)\n";
    }
}

// ---------------- PERFORMANCE CHART ----------------

struct TestResult {
    std::string testName;
    double singleThreadTime;
    double time8Threads;
    double time16Threads;
    double speedup8Threads;
    double speedup16Threads;
};

void printPerformanceChart(const std::vector<TestResult>& results) {
    std::cout << "\n" << std::string(155, '=') << "\n";
    std::cout << std::setw(75) << "PERFORMANCE COMPARISON CHART\n";
    std::cout << std::setw(75) << "(Lower times = Better Performance)\n";
    std::cout << std::string(155, '=') << "\n\n";
    
    // Header
    std::cout << std::left << std::setw(20) << "Test Name"
              << std::setw(20) << "Single(ms)"
              << std::setw(20) << "8 Threads(ms)"
              << std::setw(20) << "16 Threads(ms)"
              << std::setw(20) << "8T Speedup(%)"
              << std::setw(20) << "16T Speedup(%)"
              << std::setw(20) << "8T Efficiency(%)"
              << std::setw(20) << "16T Efficiency(%)" << "\n";
    
    std::cout << std::string(155, '-') << "\n";
    
    // Data rows
    for (const auto& result : results) {
        double efficiency8 = (result.speedup8Threads / 8.0) * 100.0;
        double efficiency16 = (result.speedup16Threads / 16.0) * 100.0;
        
        std::cout << std::left << std::setw(20) << result.testName;
        
        // Format each column with proper precision
        std::cout << std::setw(20) << std::fixed << std::setprecision(2) << result.singleThreadTime;
        std::cout << std::setw(20) << std::fixed << std::setprecision(2) << result.time8Threads;
        std::cout << std::setw(20) << std::fixed << std::setprecision(2) << result.time16Threads;
        std::cout << std::setw(20) << std::fixed << std::setprecision(2) << result.speedup8Threads;
        std::cout << std::setw(20) << std::fixed << std::setprecision(2) << result.speedup16Threads;
        std::cout << std::setw(20) << std::fixed << std::setprecision(1) << efficiency8;
        std::cout << std::setw(20) << std::fixed << std::setprecision(1) << efficiency16 << std::endl;
    }
    
    std::cout << std::string(155, '-') << "\n";
    
    // Summary statistics
    double avgSpeedup8 = 0, avgSpeedup16 = 0;
    for (const auto& result : results) {
        avgSpeedup8 += result.speedup8Threads;
        avgSpeedup16 += result.speedup16Threads;
    }
    avgSpeedup8 /= results.size();
    avgSpeedup16 /= results.size();
    
    std::cout << std::left << std::setw(20) << "AVERAGE";
    std::cout << std::setw(20) << "";
    std::cout << std::setw(20) << "";
    std::cout << std::setw(20) << "";
    std::cout << std::setw(20) << std::fixed << std::setprecision(2) << avgSpeedup8;
    std::cout << std::setw(20) << std::fixed << std::setprecision(2) << avgSpeedup16;
    std::cout << std::setw(20) << std::fixed << std::setprecision(1) << (avgSpeedup8 / 8.0) * 100.0;
    std::cout << std::setw(20) << std::fixed << std::setprecision(1) << (avgSpeedup16 / 16.0) * 100.0 << std::endl;
    
    std::cout << std::string(155, '=') << "\n\n";
    
    // Performance interpretation
    std::cout << "PERFORMANCE INTERPRETATION:\n";
    std::cout << "Speedup > 1.0: Multi-threading provides performance benefit\n";
    std::cout << "Speedup < 1.0: Overhead exceeds parallelization benefits\n";
    std::cout << "Efficiency: How well we utilize available threads (100% = perfect scaling)\n";
    std::cout << "Times shown are for completing the same amount of work\n\n";
}

// ---------------- MAIN BENCHMARKS ----------------

int main() {
    std::cout << "=== ThreadPool Job Scheduler Benchmarks ===\n";
    std::cout << "Hardware threads: " << std::thread::hardware_concurrency() << "\n\n";

    // Configuration
    int matrixSize = 120;        // Adjust for your machine
    int sieveLimit = 100000;     // Adjust for your machine
    int fibNumber = 100;          // Fibonacci number to calculate
    int mandelbrotIterations = 1000; // Mandelbrot iterations
    int jobs = 8;                // Number of jobs submitted in parallel
    int iterations = 3;          // Average over runs
    int threads = std::thread::hardware_concurrency();
    int thread2 = threads / 2;

    // Create thread pools for different configurations
    ThreadPool pool8(thread2);
    ThreadPool pool16(threads);

    std::cout << "Running benchmarks...\n\n";

    // Vector to store results for the chart
    std::vector<TestResult> results;

    // Test 1: Matrix Multiplication
    std::cout << "Testing Matrix Multiplication...\n";
    double singleMat = benchmarkSingle([&]() { matrixMultiply(matrixSize); }, iterations);
    double multiMat8 = benchmarkMulti(pool8, [&]() { matrixMultiply(matrixSize); }, jobs, iterations);
    double multiMat16 = benchmarkMulti(pool16, [&]() { matrixMultiply(matrixSize); }, jobs, iterations);
    
    double perJobTime8 = multiMat8 / jobs;
    double perJobTime16 = multiMat16 / jobs;
    double speedup8 = singleMat / perJobTime8;
    double speedup16 = singleMat / perJobTime16;
    
    results.push_back({
        "Matrix Multiply",
        singleMat,
        perJobTime8,
        perJobTime16,
        speedup8,
        speedup16
    });

    // Test 2: Prime Sieve
    std::cout << "Testing Prime Sieve...\n";
    double singleSieve = benchmarkSingle([&]() { primeSieve(sieveLimit); }, iterations);
    double multiSieve8 = benchmarkMulti(pool8, [&]() { primeSieve(sieveLimit); }, jobs, iterations);
    double multiSieve16 = benchmarkMulti(pool16, [&]() { primeSieve(sieveLimit); }, jobs, iterations);
    
    perJobTime8 = multiSieve8 / jobs;
    perJobTime16 = multiSieve16 / jobs;
    speedup8 = singleSieve / perJobTime8;
    speedup16 = singleSieve / perJobTime16;
    
    results.push_back({
        "Prime Sieve",
        singleSieve,
        perJobTime8,
        perJobTime16,
        speedup8,
        speedup16
    });

    // Test 3: Fibonacci
    std::cout << "Testing Fibonacci...\n";
    double singleFib = benchmarkSingle([&]() { fibonacci(fibNumber); }, iterations);
    double multiFib8 = benchmarkMulti(pool8, [&]() { fibonacci(fibNumber); }, jobs, iterations);
    double multiFib16 = benchmarkMulti(pool16, [&]() { fibonacci(fibNumber); }, jobs, iterations);
    
    perJobTime8 = multiFib8 / jobs;
    perJobTime16 = multiFib16 / jobs;
    speedup8 = singleFib / perJobTime8;
    speedup16 = singleFib / perJobTime16;
    
    results.push_back({
        "Fibonacci",
        singleFib,
        perJobTime8,
        perJobTime16,
        speedup8,
        speedup16
    });

    // Test 4: Mandelbrot Set
    std::cout << "Testing Mandelbrot Set...\n";
    double singleMandel = benchmarkSingle([&]() { mandelbrotSet(mandelbrotIterations); }, iterations);
    double multiMandel8 = benchmarkMulti(pool8, [&]() { mandelbrotSet(mandelbrotIterations); }, jobs, iterations);
    double multiMandel16 = benchmarkMulti(pool16, [&]() { mandelbrotSet(mandelbrotIterations); }, jobs, iterations);
    
    perJobTime8 = multiMandel8 / jobs;
    perJobTime16 = multiMandel16 / jobs;
    speedup8 = singleMandel / perJobTime8;
    speedup16 = singleMandel / perJobTime16;
    
    results.push_back({
        "Mandelbrot Set",
        singleMandel,
        perJobTime8,
        perJobTime16,
        speedup8,
        speedup16
    });

    // Configuration summary
    std::cout << "BENCHMARK CONFIGURATION:\n";
    std::cout << "  Jobs per test: " << jobs << "\n";
    std::cout << "  Iterations: " << iterations << "\n";
    std::cout << "  Matrix size: " << matrixSize << "x" << matrixSize << "\n";
    std::cout << "  Sieve limit: " << sieveLimit << "\n";
    std::cout << "  Fibonacci number: " << fibNumber << "\n";
    std::cout << "  Mandelbrot iterations: " << mandelbrotIterations << "\n\n";

    std::cout << "Benchmarks completed successfully!\n";

    
    // Display the performance chart
    printPerformanceChart(results);

    return 0;
}
